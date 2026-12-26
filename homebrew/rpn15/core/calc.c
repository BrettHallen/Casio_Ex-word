/* calc.c - see calc.h. The numbers after "Error" are the 15C's own: 0 math, 1 matrix where a number belongs, 2 statistics, 3 register or
 * element, 4 line or label, 5 too many subroutines, 6 flag, 7 SOLVE in SOLVE, 8 no root, 10 memory, 11 matrix sizes. */
#include "calc.h"
#include <string.h>

struct calc C;
#define X C.st[0]
#define Y C.st[1]
#define Z C.st[2]
#define T C.st[3]
#define CPLX C.flag[8]
#define OK NO_ERR
#define CK(e) do { int e_ = (e); if (e_ != OK) return e_; } while (0)

void calc_reset(void)
{
	memset(&C, 0, sizeof C);
	C.dd = 19; C.digits = 4; C.result = 1; C.err = OK;
}

/* ---- stack ---- */
static void lift(void)
{
	memmove(C.st + 1, C.st, 3 * sizeof(num));
	if (CPLX) memmove(C.im + 1, C.im, 3 * sizeof(num));
	C.im[0] = N0;
}
static void drop(void)
{
	memmove(C.st, C.st + 1, 3 * sizeof(num));
	memmove(C.im, C.im + 1, 3 * sizeof(num));
}
static bool nl, imc;                    /* nolift and imclear as the key before this one left them */
static void push(num v)
{
	if (!nl) lift(); else if (imc) C.im[0] = N0;
	X = v;
	nl = false;
}
static void setx(num v) { X = n_round(v); }
static cnum cx(void) { cnum r = { X, C.im[0] }; return r; }
static cnum cy(void) { cnum r = { Y, C.im[1] }; return r; }
static void setc(cnum v) { X = n_round(v.re); C.im[0] = n_round(v.im); }
static void result2(num v) { drop(); setx(v); }

/* ---- matrices ---- */
static int cells(int m) { return C.mat[m].rows * C.mat[m].cols; }
static int first(int m) { int i, at = C.dd + 1; for (i = 1; i < m; i++) at += cells(i); return at; }
int calc_used(void) { return first(6); }
num *calc_el(int m, int r, int c) { return &C.el[first(m) + r * C.mat[m].cols + c]; }
/* new size. The elements keep their order, as on the 15C, and new ones are 0 */
static int resize(int m, int r, int c)
{
	int at = first(m), old = cells(m), end = calc_used(), n = r * c;
	if (end - old + n > MAXREG) return 10;
	memmove(&C.el[at + n], &C.el[at + old], (size_t)(end - at - old) * sizeof(num));
	if (n > old) memset(&C.el[at + old], 0, (size_t)(n - old) * sizeof(num));
	if (r != C.mat[m].rows || c != C.mat[m].cols) C.mat[m].lu = 0;
	C.mat[m].rows = (uint8_t)r; C.mat[m].cols = (uint8_t)c;
	return OK;
}
static int copy(int to, int from)
{
	if (to == from) return OK;
	CK(resize(to, C.mat[from].rows, C.mat[from].cols));
	memcpy(calc_el(to, 0, 0), calc_el(from, 0, 0), (size_t)cells(from) * sizeof(num));
	C.mat[to] = C.mat[from];
	return OK;
}
static num tmp[MAXREG];                 /* the work space of one matrix function */
static int put_tmp(int m, int r, int c)
{
	CK(resize(m, r, c));
	memcpy(calc_el(m, 0, 0), tmp, (size_t)(r * c) * sizeof(num));
	C.mat[m].lu = 0;
	return OK;
}
static num dot(num sum, num a, num b) { return n_add(sum, n_mul(a, b)); }
/* LU decomposition in place, swapping rows. A pivot of 0 becomes a very small number, so that a singular matrix still has
 * an (enormous) inverse, as on the 15C. *zero says that it happened */
static void lu(int m, bool *zero)
{
	int n = C.mat[m].rows, i, j, k, p; num v, big, *a = calc_el(m, 0, 0);
#define A(r, c) a[(r) * n + (c)]
	if (zero) *zero = false;
	if (C.mat[m].lu) { if (zero) *zero = C.mat[m].lu == 2; return; }
	C.mat[m].lu = 1;
	for (k = 0; k < n; k++) {
		for (i = k; i < n; i++) { v = A(i, k); for (j = 0; j < k; j++) v = dot(v, n_neg(A(i, j)), A(j, k)); A(i, k) = n_round(v); }
		for (p = k, i = k + 1; i < n; i++) if (n_cmp(n_abs(A(i, k)), n_abs(A(p, k))) > 0) p = i;
		C.mat[m].piv[k] = (uint8_t)p;
		if (p != k) for (j = 0; j < n; j++) { v = A(k, j); A(k, j) = A(p, j); A(p, j) = v; }
		if (!A(k, k).s) {
			for (big = N0, i = 0; i < k; i++) if (n_cmp(n_abs(A(i, k)), big) > 0) big = n_abs(A(i, k));
			A(k, k) = big.s ? n_round(n_mul(big, n_make(1, 1, -10))) : n_make(1, 1, -99);
			if (!A(k, k).s) A(k, k) = n_make(1, 1, -99);
			C.mat[m].lu = 2;
			if (zero) *zero = true;
		}
		for (j = k + 1; j < n; j++) { v = A(k, j); for (i = 0; i < k; i++) v = dot(v, n_neg(A(k, i)), A(i, j)); A(k, j) = n_round(v); }
		for (i = k + 1; i < n; i++) A(i, k) = n_round(n_div(A(i, k), A(k, k)));
	}
}
/* solves m * x = tmp (n rows, c columns) into tmp */
static void lusolve(int m, int c)
{
	int n = C.mat[m].rows, i, j, k; num v, *a = calc_el(m, 0, 0);
	for (j = 0; j < c; j++) {
		for (k = 0; k < n; k++) { i = C.mat[m].piv[k]; if (i != k) { v = tmp[k * c + j]; tmp[k * c + j] = tmp[i * c + j]; tmp[i * c + j] = v; } }
		for (i = 0; i < n; i++) { v = tmp[i * c + j]; for (k = 0; k < i; k++) v = dot(v, n_neg(A(i, k)), tmp[k * c + j]); tmp[i * c + j] = v; }
		for (i = n - 1; i >= 0; i--) {
			for (v = tmp[i * c + j], k = i + 1; k < n; k++) v = dot(v, n_neg(A(i, k)), tmp[k * c + j]);
			tmp[i * c + j] = n_div(v, A(i, i));
		}
	}
	for (i = 0; i < n * c; i++) tmp[i] = n_round(tmp[i]);
#undef A
}
static num descriptor(int m) { num v = { 0, 0, 0, (uint8_t)m }; return v; }
static num scalar(num y, num x, int op)
{
	return n_round(op == K_ADD ? n_add(y, x) : op == K_SUB ? n_sub(y, x) : op == K_MUL ? n_mul(y, x) : n_div(y, x));
}
/* y op x where at least one is a matrix. The answer goes to the RESULT matrix */
static int matrix_op(int op)
{
	int a = Y.mat, b = X.mat, res = C.result, r, c, i, j, k, n; struct matrix *ma = &C.mat[a], *mb = &C.mat[b];
	if (a && b && op == K_MUL) {
		r = ma->rows; c = mb->cols; n = ma->cols;
		if (n != mb->rows || res == a || res == b) return 11;
		if (r * c > MAXREG) return 10;
		for (i = 0; i < r; i++) for (j = 0; j < c; j++) {
			num v = N0;
			for (k = 0; k < n; k++) v = dot(v, *calc_el(a, i, k), *calc_el(b, k, j));
			tmp[i * c + j] = n_round(v);
		}
	} else if (b && op == K_DIV) {                  /* inverse of X, times Y */
		n = mb->rows;
		if (n != mb->cols || (a && ma->rows != n) || (a && res == b)) return 11;
		r = n; c = a ? ma->cols : n;
		if (a) memcpy(tmp, calc_el(a, 0, 0), (size_t)(r * c) * sizeof(num));
		else for (i = 0; i < n * n; i++) tmp[i] = i % (n + 1) ? N0 : N1;
		if (!a && res != b) {                   /* 1/x leaves X alone: the decomposition is made in the result's place */
			CK(copy(res, b)); lu(res, 0); lusolve(res, c);
		} else { lu(b, 0); lusolve(b, c); }
		if (!a) for (i = 0; i < n * n; i++) tmp[i] = n_round(n_mul(tmp[i], Y));
	} else {
		if (a && b && (ma->rows != mb->rows || ma->cols != mb->cols || op == K_DIV)) return 11;
		if (!b && op == K_DIV && !X.s) return 0;
		r = C.mat[a ? a : b].rows; c = C.mat[a ? a : b].cols;
		for (i = 0; i < r * c; i++) tmp[i] = scalar(a ? calc_el(a, 0, 0)[i] : Y, b ? calc_el(b, 0, 0)[i] : X, op);
	}
	CK(put_tmp(res, r, c));
	drop();
	X = descriptor(res);
	return OK;
}
static int transpose(int m)
{
	int r = C.mat[m].rows, c = C.mat[m].cols, i, j;
	for (i = 0; i < r; i++) for (j = 0; j < c; j++) tmp[j * r + i] = *calc_el(m, i, j);
	return put_tmp(m, c, r);
}
static int matrix_fn(int f)
{
	int m = X.mat, a = Y.mat, r = C.mat[m].rows, c = C.mat[m].cols, res = C.result, i, j, k; num v, w; bool zero;
	if (f == 0) { for (i = 1; i < 6; i++) resize(i, 0, 0); return OK; }
	if (f == 1) { if (C.dd < 1) return 3; C.el[0] = C.el[1] = N1; return OK; }
	if (!m && f != 7 && f != 8) return 11;
	switch (f) {
	case 2:                                         /* X over Y becomes X, -Y; Y, X */
		if (r % 2) return 11;
		if (r * c * 2 > MAXREG) return 10;
		for (i = 0; i < r; i++) for (j = 0; j < c; j++) {
			tmp[i * 2 * c + j] = *calc_el(m, i, j);
			tmp[(i + r / 2) % r * 2 * c + c + j] = i < r / 2 ? *calc_el(m, i, j) : n_neg(*calc_el(m, i, j));
		}
		return put_tmp(m, r, 2 * c);
	case 3:
		if (c % 2) return 11;
		for (i = 0; i < r; i++) for (j = 0; j < c / 2; j++) tmp[i * (c / 2) + j] = *calc_el(m, i, j);
		return put_tmp(m, r, c / 2);
	case 4: return transpose(m);
	case 5:                                         /* transpose of Y, times X */
		if (!a || res == m || res == a || C.mat[a].rows != r) return 11;
		if (C.mat[a].cols * c > MAXREG) return 10;
		for (i = 0; i < C.mat[a].cols; i++) for (j = 0; j < c; j++) {
			for (v = N0, k = 0; k < r; k++) v = dot(v, *calc_el(a, k, i), *calc_el(m, k, j));
			tmp[i * c + j] = n_round(v);
		}
		i = C.mat[a].cols;
		CK(put_tmp(res, i, c)); drop(); X = descriptor(res);
		return OK;
	case 6:                                         /* RESULT - Y X */
		if (!a || res == m || res == a || C.mat[a].cols != r || C.mat[res].rows != C.mat[a].rows || C.mat[res].cols != c) return 11;
		for (i = 0; i < C.mat[a].rows; i++) for (j = 0; j < c; j++) {
			for (v = *calc_el(res, i, j), k = 0; k < r; k++) v = dot(v, n_neg(*calc_el(a, i, k)), *calc_el(m, k, j));
			tmp[i * c + j] = n_round(v);
		}
		CK(put_tmp(res, C.mat[a].rows, c)); drop(); X = descriptor(res);
		return OK;
	case 7: case 8:                                 /* row norm; Frobenius norm. On a number they skip a line */
		if (!m) { if (f == 8) X = n_abs(X); if (C.run) C.pc++; return OK; }
		for (w = v = N0, i = 0; i < r; i++) {
			if (f == 7) v = N0;
			for (j = 0; j < c; j++) { num e = *calc_el(m, i, j); v = f == 7 ? n_add(v, n_abs(e)) : dot(v, e, e); }
			if (n_cmp(v, w) > 0) w = v;
		}
		C.im[0] = N0; setx(f == 7 ? w : n_sqrt(v));
		return OK;
	default:                                        /* determinant */
		if (r != c || !r) return 11;
		CK(copy(res, m)); lu(res, &zero);
		for (v = N1, i = 0; i < r; i++) { v = n_mul(v, *calc_el(res, i, i)); if (C.mat[res].piv[i] != i) v = n_neg(v); }
		C.im[0] = N0; setx(zero ? N0 : v);
		return OK;
	}
}
/* complex matrices: real and imaginary parts next to each other (as typed) <-> all real parts above all imaginary ones */
static int partition(bool apart)
{
	int m = X.mat, r = C.mat[m].rows, c = C.mat[m].cols, i, j;
	if (apart ? c % 2 : r % 2) return 11;
	if (apart) {
		for (i = 0; i < r; i++) for (j = 0; j < c; j++) tmp[(i + j % 2 * r) * (c / 2) + j / 2] = *calc_el(m, i, j);
		return put_tmp(m, r * 2, c / 2);
	}
	for (i = 0; i < r; i++) for (j = 0; j < c; j++) tmp[i % (r / 2) * 2 * c + j * 2 + i / (r / 2)] = *calc_el(m, i, j);
	return put_tmp(m, r / 2, c * 2);
}

/* ---- registers ---- */
static int element(int m, num row, num col, num **at)
{
	int r, c;
	if (row.mat || col.mat) return 1;
	r = n_toint(n_abs(row)); c = n_toint(n_abs(col));
	if (r < 1 || c < 1 || r > C.mat[m].rows || c > C.mat[m].cols) return 3;
	*at = calc_el(m, r - 1, c - 1);
	return OK;
}
/* the register that a key names: 0-9, .0-.9 (50-59), A-E (an element of that matrix), (i), I. *m: the matrix it is in, or 0 */
static int reg(int k, num **at, int *m)
{
	int n = k < 10 ? k : k - 40;
	*m = 0;
	if (k == K_TAN) { *at = &C.I; return OK; }
	if (k >= 11 && k <= 15) *m = k - 10;
	else if (k == K_COS) { *m = C.I.mat; n = n_toint(n_abs(C.I)); }
	if (*m) return C.dd < 1 ? 3 : element(*m, C.el[0], C.el[1], at);
	if (n > C.dd) return 3;
	*at = &C.el[n];
	return OK;
}
/* USER mode: on to the next element. After the last one a program skips a line */
static void advance(int m)
{
	num *r = &C.el[0], *c = &C.el[1];
	*c = n_round(n_add(*c, N1));
	if (n_cmp(*c, n_int(C.mat[m].cols)) <= 0) return;
	*c = N1;
	*r = n_round(n_add(*r, N1));
	if (n_cmp(*r, n_int(C.mat[m].rows)) <= 0) return;
	*r = N1;
	if (C.run) C.pc++;
}
static int arith(num *to, num a, num b, int op)
{
	if (a.mat || b.mat) return 1;
	if (op == K_DIV && !b.s) return 0;
	*to = scalar(a, b, op);
	return OK;
}
static bool is_op(int k) { return k == K_ADD || k == K_SUB || k == K_MUL || k == K_DIV; }
static int store(int a, int b, bool user)
{
	num *at, v; int m;
	if (is_op(a)) { CK(reg(b, &at, &m)); return arith(at, *at, X, a); }
	switch (a) {
	case K_CHS:                                     /* STO MATRIX */
		m = b - 10;
		if (X.mat) return copy(m, X.mat);
		for (a = 0; a < cells(m); a++) calc_el(m, 0, 0)[a] = X;
		C.mat[m].lu = 0;
		return OK;
	case K_G:                                       /* Z into row Y, column X */
		m = b == K_COS ? C.I.mat : b - 10;
		if (!m) return 11;
		CK(element(m, Y, X, &at));
		if (Z.mat) return 1;
		*at = Z; drop(); drop();
		return OK;
	case K_EEX: if (!X.mat) return 11; C.result = X.mat; return OK;
	case K_ENT:                                   /* STO RAN# */
		if (X.mat) return 1;
		v = n_frac(n_abs(X));
		C.seed = v.m / 100000000;                       /* 10 digits after the point */
		for (m = v.e; m < -1 && C.seed; m++) C.seed /= 10;
		return OK;
	}
	CK(reg(a, &at, &m));
	if (m && X.mat) return 1;
	*at = X;
	if (m && user) advance(m);
	return OK;
}
static int recall(int a, int b, bool user)
{
	num *at, v; int m, n;
	if (is_op(a)) { CK(reg(b, &at, &m)); v = *at; return arith(&X, X, v, a); }
	switch (a) {
	case K_CHS: push(descriptor(b - 10)); return OK;
	case K_SIN:                                     /* RCL DIM */
		if (b == K_COS) { push(n_int(C.dd)); return OK; }
		m = b == K_TAN ? C.I.mat : b - 10;
		if (!m) return 11;
		push(n_int(C.mat[m].rows)); push(n_int(C.mat[m].cols));
		return OK;
	case K_G:
		m = b == K_COS ? C.I.mat : b - 10;
		if (!m) return 11;
		CK(element(m, Y, X, &at));
		v = *at; drop(); X = v;
		return OK;
	case K_EEX: push(descriptor(C.result)); return OK;
	case K_ENT: push(n_make(1, C.seed, -10)); return OK;
	case K_SIGMA:
		if (C.dd < 7) return 3;
		push(C.el[5]); push(C.el[3]);
		return OK;
	}
	CK(reg(a, &at, &m));
	v = *at; n = m;
	if (n && user) advance(n);
	push(v);
	return OK;
}
static int loop(int k, bool dse)                        /* nnnnn.xxxyy */
{
	num *at, f; int m, x, y, i; num n;
	CK(reg(k, &at, &m));
	if (at->mat) return 1;
	n = n_trunc(*at);
	f = n_abs(n_sub(*at, n));
	if (f.s) f.e = (int16_t)(f.e + 5);
	i = n_toint(f);
	x = i / 100; y = i % 100;
	n = n_add(n, n_int(dse ? -(y ? y : 1) : y ? y : 1));
	/* the fraction stays as it is, whichever side of 0 the count is on */
	f = n_frac(*at);
	if (n.s && f.s && n.s != f.s) f = n_neg(f);
	*at = n_round(n_add(n, f));
	if (dse ? n_cmp(n, n_int(x)) <= 0 : n_cmp(n, n_int(x)) > 0) if (C.run) C.pc++;
	return OK;
}

/* ---- statistics, in R2-R7 ---- */
#define SN  C.el[2]
#define SX  C.el[3]
#define SXX C.el[4]
#define SY  C.el[5]
#define SYY C.el[6]
#define SXY C.el[7]
static int sums(void)
{
	int i;
	if (C.dd < 7) return 3;
	for (i = 2; i < 8; i++) if (C.el[i].mat) return 1;
	return OK;
}
static int sigma(int sign)
{
	num s = n_int(sign), x = X, y = Y;
	if (x.mat || y.mat) return 1;
	CK(sums());
	SN = n_round(n_add(SN, s)); SX = n_round(n_add(SX, n_mul(s, x))); SY = n_round(n_add(SY, n_mul(s, y)));
	SXX = n_round(n_add(SXX, n_mul(s, n_mul(x, x)))); SYY = n_round(n_add(SYY, n_mul(s, n_mul(y, y))));
	SXY = n_round(n_add(SXY, n_mul(s, n_mul(x, y))));
	X = SN;
	return OK;
}
static num cov(num ab, num a, num b) { return n_sub(n_mul(SN, ab), n_mul(a, b)); }
static int stats(int f)                         /* 0 mean, 1 standard deviation, 2 line, 3 estimate and r */
{
	num m, n, p, a, b, d;
	CK(sums());
	if (X.mat && f == 3) return 1;
	if (!SN.s) return 2;
	m = cov(SXX, SX, SX); n = cov(SYY, SY, SY); p = cov(SXY, SX, SY);
	if (f == 0) { a = n_div(SY, SN); b = n_div(SX, SN); }
	else if (f == 1) {
		d = n_mul(SN, n_sub(SN, N1));
		if (!d.s || n_div(m, d).s < 0 || n_div(n, d).s < 0) return 2;
		a = n_sqrt(n_div(n, d)); b = n_sqrt(n_div(m, d));
	} else {
		if (!m.s) return 2;
		d = n_mul(SN, m);
		if (f == 2) { a = n_div(p, m); b = n_div(n_sub(n_mul(m, SY), n_mul(p, SX)), d); }
		else {
			num mn = n_mul(m, n);
			if (mn.s <= 0) return 2;
			a = n_div(p, n_sqrt(mn));
			b = n_div(n_add(n_mul(m, SY), n_mul(p, n_sub(n_mul(SN, X), SX))), d);
			lift(); C.im[0] = C.im[1] = N0;
			Y = n_round(a); X = n_round(b);
			return OK;
		}
	}
	push(n_round(a)); push(n_round(b));
	C.im[0] = C.im[1] = N0;
	return OK;
}

/* ---- functions of X ---- */
static cnum c_i(cnum a) { cnum r = { n_neg(a.im), a.re }; return r; }            /* i * a */
static cnum c_minus_i(cnum a) { cnum r = { a.im, n_neg(a.re) }; return r; }
static cnum c_add(cnum a, cnum b) { cnum r = { n_add(a.re, b.re), n_add(a.im, b.im) }; return r; }
static cnum c_neg(cnum a) { cnum r = { n_neg(a.re), n_neg(a.im) }; return r; }
static cnum c_scale(cnum a, num s) { cnum r = { n_mul(a.re, s), n_mul(a.im, s) }; return r; }
static const cnum C1 = { { 100000000000000000ull, 0, 1, 0 }, { 0, 0, 0, 0 } };
static cnum c_trig(int f, cnum a)
{
	num s, c, sh = n_sinh(a.im), ch = n_cosh(a.im); cnum r;
	n_sincos(a.re, RAD, &s, &c);
	if (f == K_SIN) { r.re = n_mul(s, ch); r.im = n_mul(c, sh); return r; }
	if (f == K_COS) { r.re = n_mul(c, ch); r.im = n_neg(n_mul(s, sh)); return r; }
	if (n_cmp(n_abs(a.im), n_int(30)) > 0) { r.re = N0; r.im = N1; r.im.s = a.im.s; return r; }
	{ num d = n_add(n_mul(c, c), n_mul(sh, sh)); if (!d.s) d = n_make(1, 1, -999); r.re = n_div(n_mul(s, c), d); r.im = n_div(n_mul(sh, ch), d); }
	return r;
}
static cnum c_atanh(cnum a)                             /* (ln(1+a) - ln(1-a)) / 2 */
{
	return c_scale(c_add(c_ln(c_add(C1, a)), c_neg(c_ln(c_add(C1, c_neg(a))))), n_make(1, 5, -1));
}
static cnum c_asinh(cnum a)                             /* ln(a + sqrt(a^2 + 1)), on the side where nothing cancels */
{
	bool neg = a.re.s < 0 || (!a.re.s && a.im.s < 0); cnum r;
	if (neg) a = c_neg(a);
	r = c_ln(c_add(a, c_sqrt(c_add(c_mul(a, a), C1))));
	return neg ? c_neg(r) : r;
}
static cnum c_arc(int f, cnum a)
{
	cnum r;
	if (f == K_TAN) return c_minus_i(c_atanh(c_i(a)));
	r = c_minus_i(c_asinh(c_i(a)));
	if (f == K_COS) { r = c_neg(r); r.re = n_add(r.re, n_half(NPI)); }
	return r;
}
static bool c_pole(cnum a) { return !a.re.s && !a.im.s; }
static int complex_fn(ins i)                            /* functions that differ in complex mode; -2: not one of those */
{
	cnum a = cx(), r;
	switch (i) {
	case KEY1(K_SQRT): r = c_sqrt(a); break;
	case KEY2(K_G, K_SQRT): r = c_mul(a, a); break;
	case KEY1(K_EXP): r = c_exp(a); break;
	case KEY2(K_G, K_EXP): if (c_pole(a)) return 0; r = c_ln(a); break;
	case KEY1(K_POW10): r = c_exp(c_scale(a, n_ln(N10))); break;
	case KEY2(K_G, K_POW10): if (c_pole(a)) return 0; r = c_ln(a); r.re = n_div(r.re, n_ln(N10)); r.im = n_div(r.im, n_ln(N10)); break;
	case KEY1(K_INV): if (c_pole(a)) return 0; r = c_div(C1, a); break;
	case KEY2(K_G, K_CHS): r.re = n_hypot(a.re, a.im); r.im = N0; break;
	case KEY1(K_SIN): case KEY1(K_COS): case KEY1(K_TAN): r = c_trig((int)(i & 255), a); break;
	case KEY2(K_G, K_SIN): case KEY2(K_G, K_COS): case KEY2(K_G, K_TAN): r = c_arc((int)(i >> 8 & 255), a); break;
	case KEY3(K_F, K_GTO, K_SIN): r = c_minus_i(c_trig(K_SIN, c_i(a))); break;
	case KEY3(K_F, K_GTO, K_COS): r = c_trig(K_COS, c_i(a)); break;
	case KEY3(K_F, K_GTO, K_TAN): r = c_minus_i(c_trig(K_TAN, c_i(a))); break;
	case KEY3(K_G, K_GTO, K_SIN): r = c_asinh(a); break;
	case KEY3(K_G, K_GTO, K_COS):
		r = c_ln(c_add(a, c_mul(c_sqrt(c_add(a, C1)), c_sqrt(c_add(a, c_neg(C1))))));
		break;
	case KEY3(K_G, K_GTO, K_TAN):
		if (!a.im.s && !n_cmp(n_abs(a.re), N1)) return 0;
		r = c_atanh(a); break;
	case KEY2(K_F, 1):                              /* to rectangular: angle in the imaginary part */
		{ num s, c; n_sincos(a.im, C.unit, &s, &c); r.re = n_mul(a.re, c); r.im = n_mul(a.re, s); }
		break;
	case KEY2(K_G, 1): r.re = n_hypot(a.re, a.im); r.im = n_from_rad(n_atan2(a.im, a.re), C.unit); break;
	default: return -2;
	}
	setc(r);
	return OK;
}
static num to_h(num a)
{
	num h = n_trunc(n_abs(a)), f = n_mul(n_sub(n_abs(a), h), n_int(100)), m = n_trunc(f), s = n_mul(n_sub(f, m), n_int(100));
	h = n_add(h, n_divi(n_add(n_mul(m, n_int(60)), s), 3600));
	return a.s < 0 ? n_neg(h) : h;
}
/* The 15C cuts the seconds off after 10 digits, but a time less than one unit in the 10th digit short of a whole second becomes that second:
 * 1.395833333 hours is 1.2345, not 1.234499999 */
static num to_hms(num a)
{
	num t = n_mul(n_abs(a), n_int(3600)), u = n_make(1, 9, a.e - 10), w, h, m; int i;
	if (!a.s) return a;
	w = n_trunc(n_add(t, n_mul(u, n_int(3600))));
	if (a.e < 5 && n_cmp(w, t) > 0) t = w;
	h = n_trunc(n_divi(t, 3600));
	t = n_sub(t, n_mul(h, n_int(3600)));
	m = n_trunc(n_divi(t, 60));
	t = n_sub(t, n_mul(m, n_int(60)));
	h = n_add(h, n_add(n_divi(m, 100), n_divi(t, 10000)));
	/* cut off where a's own digits end */
	for (u = N1, u.m = 1, i = h.e - (a.e - 9); i < 17 && i >= 0; i++) u.m *= 10;
	if (h.s) h.m -= h.m % u.m;
	return a.s < 0 ? n_neg(h) : h;
}
static num rnd(num a) { return n_digits(a, C.mode == FIX ? (a.e + 1 + C.digits < 0 ? -1 : a.e + 1 + C.digits) : C.digits + 1); }
static int real_fn(ins i)                               /* functions of the number in X; -2: not one of those */
{
	num a = X, r, s, c;
	switch (i) {
	case KEY1(K_SQRT): if (a.s < 0) return 0; r = n_sqrt(a); break;
	case KEY2(K_G, K_SQRT): r = n_mul(a, a); break;
	case KEY1(K_EXP): r = n_exp(a); break;
	case KEY2(K_G, K_EXP): if (a.s <= 0) return 0; r = n_ln(a); break;
	case KEY1(K_POW10): r = n_pow10(a); break;
	case KEY2(K_G, K_POW10): if (a.s <= 0) return 0; r = n_div(n_ln(a), n_ln(N10)); break;
	case KEY1(K_INV): if (!a.s) return 0; r = n_div(N1, a); break;
	case KEY2(K_G, K_CHS): r = n_abs(a); break;
	case KEY1(K_SIN): n_sincos(a, C.unit, &r, &c); break;
	case KEY1(K_COS): n_sincos(a, C.unit, &s, &r); break;
	case KEY1(K_TAN): n_sincos(a, C.unit, &s, &c); r = n_div(s, c); break;
	case KEY2(K_G, K_SIN): if (n_cmp(n_abs(a), N1) > 0) return 0; r = n_from_rad(n_asin(a), C.unit); break;
	case KEY2(K_G, K_COS): if (n_cmp(n_abs(a), N1) > 0) return 0; r = n_from_rad(n_acos(a), C.unit); break;
	case KEY2(K_G, K_TAN): r = n_from_rad(n_atan(a), C.unit); break;
	case KEY3(K_F, K_GTO, K_SIN): r = n_sinh(a); break;
	case KEY3(K_F, K_GTO, K_COS): r = n_cosh(a); break;
	case KEY3(K_F, K_GTO, K_TAN): r = n_tanh(a); break;
	case KEY3(K_G, K_GTO, K_SIN): r = n_asinh(a); break;
	case KEY3(K_G, K_GTO, K_COS): if (n_cmp(a, N1) < 0) return 0; r = n_acosh(a); break;
	case KEY3(K_G, K_GTO, K_TAN): if (n_cmp(n_abs(a), N1) >= 0) return 0; r = n_atanh(a); break;
	case KEY2(K_F, 0): r = n_fact(a); break;
	case KEY2(K_F, 2): r = to_hms(a); break;
	case KEY2(K_G, 2): r = to_h(a); break;
	case KEY2(K_F, 3): r = n_to_rad(a, DEG); break;
	case KEY2(K_G, 3): r = n_from_rad(a, DEG); break;
	case KEY2(K_F, K_STO): r = n_frac(a); break;
	case KEY2(K_G, K_STO): r = n_trunc(a); break;
	case KEY2(K_G, K_XY): r = rnd(a); break;
	default: return -2;
	}
	setx(r);
	return OK;
}
static bool whole(num a) { return a.s >= 0 && !n_frac(a).s; }
static int choose(bool order)                           /* Py,x and Cy,x */
{
	num y = Y, x = X, r = N1, k;
	if (y.mat || x.mat) return 1;
	if (!whole(y) || !whole(x) || n_cmp(x, y) > 0) return 0;
	if (!order && n_cmp(n_sub(y, x), x) < 0) x = n_sub(y, x);
	y = n_sub(y, x);
	for (k = N1; n_cmp(k, x) <= 0 && r.e < 100; k = n_add(k, N1)) {
		r = n_mul(r, n_add(y, k));
		if (!order) r = n_div(r, k);
	}
	result2(r);
	return OK;
}
static int power(void)
{
	num y = Y, x = X, r; bool neg = false;
	if (y.mat || x.mat) return 1;
	if (CPLX) {
		cnum b = cy(), e = cx();
		if (c_pole(b)) { if (e.re.s <= 0) return 0; r = N0; result2(r); C.im[0] = N0; return OK; }
		b = c_exp(c_mul(e, c_ln(b)));
		drop(); setc(b);
		return OK;
	}
	if (!y.s) { if (x.s <= 0) return 0; result2(N0); return OK; }
	if (y.s < 0) {
		if (n_frac(x).s) return 0;
		neg = n_mod(n_abs(x), N2).s;
		y.s = 1;
	}
	r = n_exp(n_mul(x, n_ln(y)));
	result2(neg ? n_neg(r) : r);
	return OK;
}
static int test(int t)                                  /* TEST 0-9, 10 = x<=y, 11 = x=0. 1: true, 0: false, -3: matrix */
{
	bool im = CPLX, same = im && !n_cmp(C.im[0], C.im[1]), zero = im && !C.im[0].s; int d;
	if (t == 0 || t == 11) return (X.mat ? 0 : !X.s && (!im || zero)) == (t == 11);
	if (t == 5 || t == 6) return (X.mat || Y.mat ? X.mat == Y.mat : !n_cmp(X, Y) && (!im || same)) == (t == 5);
	if (X.mat || (t > 6 && Y.mat)) return -3;
	d = t > 6 ? n_cmp(X, Y) : X.s;
	return t == 1 || t == 7 ? d > 0 : t == 2 || t == 8 ? d < 0 : t == 3 || t == 9 ? d >= 0 : d <= 0;
}

/* ---- program control ---- */
static int find(int k)                                  /* the line with this label, looking from the current line down and round; or 0 */
{
	int i, n = C.pc;
	for (i = 0; i < C.lines; i++) { if (n < 1 || n > C.lines) n = 1; if (C.prog[n] == KEY3(K_F, K_SST, (ins)k)) return n; n++; }
	return 0;
}
static int target(int k, int *line)
{
	int n;
	if (k == K_TAN) {
		n = C.I.mat ? 19 + C.I.mat : n_toint(C.I);      /* a matrix's name stands for the label with that letter */
		if (n < 0) { *line = -n; return -n > C.lines ? 4 : OK; }
		if (n > 24) return 4;
		k = n < 10 ? n : n < 20 ? n + 40 : n - 9;
	}
	*line = find(k);
	return *line ? OK : 4;
}
enum { RET_SOLVE = -1, RET_INTEG = -2 };
static int call(int line, int back)
{
	if (C.nret == MAXRET) return 5;
	C.ret[C.nret++] = (int16_t)back;
	C.pc = (int16_t)line;
	return OK;
}
static void fresh(void) { C.nret = 0; C.so.on = C.in_.on = false; }      /* a program started from the keyboard forgets what was going on */

static void sample(num x) { int i; for (i = 0; i < 4; i++) { C.st[i] = x; C.im[i] = N0; } }
static int solve_ask(num x)
{
	C.so.x = n_round(x);
	sample(C.so.x);
	return call(C.so.line, RET_SOLVE);
}
static int solve_begin(int line, bool kbd)
{
	struct solver *s = &C.so; num d;
	if (s->on) return 7;
	if (X.mat || Y.mat) return 1;
	memset(s, 0, sizeof *s);
	s->on = true; s->kbd = kbd; s->back = C.pc; s->line = (int16_t)line; s->a = Y; s->b = X;
	if (!n_cmp(s->a, s->b)) {
		d = s->a.s ? n_mul(s->a, n_make(1, 1, -3)) : n_make(1, 1, -3);
		s->b = n_round(n_add(s->a, d));
	}
	C.run = true;
	return solve_ask(s->a);
}
static int solve_end(num root, num before, num f, bool found)
{
	struct solver *s = &C.so;
	s->on = false;
	C.pc = s->back;
	Z = f; Y = before; X = root;
	C.im[0] = C.im[1] = C.im[2] = N0;
	C.nolift = false;
	if (s->kbd) { C.run = false; return found ? OK : 8; }
	if (!found) C.pc++;
	return OK;
}
static num between(num a, num b) { return n_round(n_half(n_add(a, b))); }
static bool inside(num c, num a, num b) { return n_cmp(a, b) < 0 ? n_cmp(a, c) < 0 && n_cmp(c, b) < 0 : n_cmp(b, c) < 0 && n_cmp(c, a) < 0; }
/* a sample is back. The secant method, kept inside the last sign change; without one, as on the 15C, steps of at most 100 times the
 * last one, and the bottom of a parabola when the function stops getting smaller */
static int solve_next(num f)
{
	struct solver *s = &C.so; num x = s->x, c, d, w; bool both, less;
	if (f.mat) return 1;
	s->count++;
	if (!f.s) return solve_end(x, s->phase ? s->b : x, f, true);
	if (f.s > 0) { s->pos = x; s->haspos = true; } else { s->neg = x; s->hasneg = true; }
	if (s->phase == 0) { s->phase = 1; s->fa = f; return solve_ask(s->b); }
	if (s->phase == 1) { s->phase = 2; s->fb = f; less = n_cmp(n_abs(f), n_abs(s->fa)) < 0;
		if (!less) { d = s->a; s->a = s->b; s->b = d; d = s->fa; s->fa = s->fb; s->fb = d; }
		x = s->b; f = s->fb;
	} else {
		less = n_cmp(n_abs(f), n_abs(s->fb)) < 0;
		if (!less && !(s->haspos && s->hasneg)) {
			/* parabola through a, b, x: go to its top or bottom */
			num u = n_sub(s->b, s->a), v = n_sub(s->b, x), p = n_mul(u, n_sub(s->fb, f)), q = n_mul(v, n_sub(s->fb, s->fa)), z = n_sub(p, q);
			s->bad++;
			if (z.s) c = n_sub(s->b, n_half(n_div(n_sub(n_mul(u, p), n_mul(v, q)), z)));
			else c = n_add(x, n_mul(n_sub(x, s->b), n_int(10)));
			c = n_round(c);
			if (!n_cmp(c, s->b) || !n_cmp(c, x) || !n_cmp(c, s->a)) c = between(x, s->b);
			if (s->bad > 25 || !n_cmp(c, s->b) || !n_cmp(c, x)) return solve_end(s->b, x, s->fb, false);
			s->a = x; s->fa = f;                    /* b stays the best one */
			return solve_ask(c);
		}
		s->a = s->b; s->fa = s->fb; s->b = x; s->fb = f;
	}
	both = s->haspos && s->hasneg;
	d = n_sub(s->fb, s->fa);
	c = d.s ? n_sub(s->b, n_div(n_mul(s->fb, n_sub(s->b, s->a)), d)) : n_add(s->b, n_mul(n_sub(s->b, s->a), n_int(10)));
	if (both) {
		num m = between(s->pos, s->neg);
		if (!inside(m, s->pos, s->neg)) {               /* no number left in between */
			if (n_cmp(n_abs(s->fa), n_abs(s->fb)) < 0) return solve_end(s->a, s->b, s->fa, true);
			return solve_end(s->b, s->a, s->fb, true);
		}
		if (s->count > 900) return solve_end(s->b, s->a, s->fb, false);
		w = n_abs(n_sub(s->pos, s->neg));
		if (!s->width.s || n_cmp(n_add(w, w), s->width) < 0) { s->width = w; s->slow = 0; } else s->slow++;
		c = n_round(c);
		if (s->slow > 2 || !inside(c, s->pos, s->neg)) {
			c = m; s->slow = 0; s->width = w;
			/* a start like 0 and 1e50: halve the exponent instead */
			if (s->pos.s == s->neg.s) { d = n_round(n_sqrt(n_mul(s->pos, s->neg))); if (s->pos.s < 0) d = n_neg(d); if (inside(d, s->pos, s->neg) && (s->pos.e - s->neg.e > 2 || s->neg.e - s->pos.e > 2)) c = d; }
		}
	} else {
		num far = n_mul(n_int(100), n_abs(n_sub(s->b, s->a)));
		if (s->count > 200) return solve_end(s->b, s->a, s->fb, false);
		d = n_sub(c, s->b);
		if (n_cmp(n_abs(d), far) > 0) c = d.s < 0 ? n_sub(s->b, far) : n_add(s->b, far);
		c = n_round(c);
		if (!n_cmp(c, s->b)) {                          /* the next number along */
			d = n_make(d.s < 0 ? -1 : 1, 1, s->b.s ? s->b.e - 9 : -99);
			c = n_round(n_add(s->b, d));
			if (++s->bad > 25) return solve_end(s->b, s->a, s->fb, false);
		}
	}
	return solve_ask(c);
}

/* Romberg's method, on samples that are closer together at the ends and never at the ends themselves (Kahan's way, HP Journal August 1980).
 * The number of digits in the display says how exact the function is, and so when to stop. */
static int integ_ask(void)
{
	struct integ *s = &C.in_; num u = n_make(1, (uint64_t)s->i * 2, 0), x, h = n_sub(s->b, s->a); int k;
	for (k = 0; k < s->level; k++) u = n_half(u);
	u = n_sub(u, N1);
	x = n_mul(n_mul(u, n_sub(n_int(3), n_mul(u, u))), n_divi(h, 4));
	sample(n_round(n_add(n_half(n_add(s->a, s->b)), x)));
	return call(s->line, RET_INTEG);
}
static int integ_begin(int line, bool kbd)
{
	struct integ *s = &C.in_;
	if (s->on) return 7;
	if (X.mat || Y.mat) return 1;
	memset(s, 0, sizeof *s);
	s->on = true; s->kbd = kbd; s->back = C.pc; s->line = (int16_t)line; s->a = Y; s->b = X; s->level = 1; s->i = 1;
	C.run = true;
	return integ_ask();
}
static int integ_next(num f)
{
	struct integ *s = &C.in_; num u, w, t, e = n_make(1, 5, -1 - C.digits); int k, n = 1 << s->level;
	if (f.mat) return 1;
	if (C.mode != FIX && f.s) e.e = (int16_t)(e.e + (C.mode == ENG ? (f.e + 99) / 3 * 3 - 99 : f.e));
	else if (C.mode != FIX) e = N0;
	u = n_make(1, (uint64_t)s->i * 2, 0);
	for (k = 0; k < s->level; k++) u = n_half(u);
	u = n_sub(u, N1);
	w = n_sub(N1, n_mul(u, u));
	s->sum = dot(s->sum, w, f); s->esum = dot(s->esum, w, e);
	s->i += 2;
	if (s->i < n) return integ_ask();
	/* (b - a) * 3/4 * sum * 2/n, then the usual table, one column more each time */
	w = n_mul(n_sub(s->b, s->a), n_divi(n_int(3), (uint32_t)n * 2));
	t = n_mul(s->sum, w);
	for (k = 0, u = N1; k < s->level; k++) {
		num was = s->row[k];
		s->row[k] = t;
		if (k + 1 == s->level) break;
		u = n_mul(u, n_int(4));
		t = n_add(t, n_div(n_sub(t, was), n_sub(u, N1)));
	}
	s->err = n_abs(n_mul(s->esum, w));
	if ((s->level > 3 && n_cmp(n_abs(n_sub(t, s->last)), s->err) <= 0 && n_cmp(n_abs(n_sub(s->last, s->before)), s->err) <= 0) || s->level == LEVELS) {
		s->on = false;
		C.pc = s->back;
		T = s->a; Z = s->b; Y = n_round(s->err); X = n_round(t);
		C.im[0] = C.im[1] = C.im[2] = C.im[3] = N0;
		C.nolift = false;
		if (s->kbd) C.run = false;
		return OK;
	}
	s->before = s->last; s->last = t;
	s->level++; s->i = 1;
	return integ_ask();
}
static int back(void)                                   /* RTN */
{
	int r;
	if (!C.nret) { C.run = false; C.pc = 0; return OK; }
	r = C.ret[--C.nret];
	if (r == RET_SOLVE) return solve_next(X);
	if (r == RET_INTEG) return integ_next(X);
	C.pc = (int16_t)r;
	return OK;
}

/* ---- one instruction ---- */
static int index_digit(int k, int *n)                   /* FIX 0-9 or I */
{
	if (k != K_TAN) { *n = k; return OK; }
	if (C.I.mat) return 1;
	*n = n_toint(n_abs(C.I));
	return OK;
}
static int two(int op)                                  /* + - * / */
{
	cnum a, b;
	if (X.mat || Y.mat) return matrix_op(op);
	if (CPLX) {
		a = cy(); b = cx();
		if (op == K_DIV) { if (c_pole(b)) return 0; a = c_div(a, b); }
		else a = op == K_MUL ? c_mul(a, b) : c_add(a, op == K_SUB ? c_neg(b) : b);
		drop(); setc(a);
		return OK;
	}
	if (op == K_DIV && !X.s) return 0;
	result2(scalar(Y, X, op));
	return OK;
}
static bool keeps_lastx(ins i)                          /* these change X but not LSTx */
{
	switch (i & 0xffff) {
	case KEY2(K_F, K_TAN) & 0xffff: case KEY2(K_F, K_SUB) & 0xffff: case KEY2(K_F, K_SIGMA) & 0xffff: case KEY2(K_F, K_ENT) & 0xffff:
	case KEY2(K_F, K_SST) & 0xffff: case KEY2(K_F, K_RS) & 0xffff: case KEY2(K_F, K_SIN) & 0xffff: case KEY2(K_F, K_EEX) & 0xffff:
	case KEY2(K_F, K_GSB) & 0xffff: case KEY2(K_F, K_XY) & 0xffff:
	case KEY2(K_G, 0) & 0xffff: case KEY2(K_G, K_DOT) & 0xffff: case KEY2(K_G, K_EEX) & 0xffff: case KEY2(K_G, K_SUB) & 0xffff:
	case KEY2(K_G, K_GSB) & 0xffff: case KEY2(K_G, K_RDN) & 0xffff: case KEY2(K_G, K_BSP) & 0xffff: case KEY2(K_G, K_ENT) & 0xffff:
	case KEY2(K_G, K_DIV) & 0xffff: case KEY2(K_G, K_MUL) & 0xffff: return true;
	}
	switch (i & 0xff) {
	case K_GTO: case K_GSB: case K_RS: case K_RDN: case K_XY: case K_ENT: case K_STO: case K_RCL: case K_CHS: return true;
	case K_F: case K_G: i = i >> 8 & 255; return i >= 4 && i <= 9 ? true : false;
	}
	return false;
}
static int exec(ins i)
{
	int a = (int)(i & 255), b = (int)(i >> 8 & 255), c = (int)(i >> 16 & 255), n, m, line; bool user = i & USER_BIT, kbd = !C.run; num v, *at; cnum z;
	i &= 0xffffff;
	switch (a) {
	case K_DIV: case K_MUL: case K_SUB: case K_ADD: return two(a);
	case K_POW: return power();
	case K_CHS:
		if (X.mat) { for (n = 0; n < cells(X.mat); n++) { at = &calc_el(X.mat, 0, 0)[n]; *at = n_neg(*at); } C.mat[X.mat].lu = 0; }
		else X = n_neg(X);
		return OK;
	case K_GTO: CK(target(b, &line)); C.pc = (int16_t)line; return OK;
	case K_GSB:
		CK(target(b, &line));
		if (kbd) { fresh(); C.pc = (int16_t)line; C.run = true; return OK; }
		return call(line, C.pc);
	case K_RS: if (kbd) { if (!C.pc) C.pc = 1; if (C.lines) C.run = true; else C.pc = 0; } else C.run = false; return OK;
	case K_RDN: v = X; z.re = C.im[0]; drop(); T = v; C.im[3] = z.re; return OK;
	case K_XY: v = X; X = Y; Y = v; v = C.im[0]; C.im[0] = C.im[1]; C.im[1] = v; return OK;
	case K_ENT: v = C.im[0]; lift(); C.im[0] = v; return OK;
	case K_SIGMA: return sigma(1);
	case K_STO: return store(b, c, user);
	case K_RCL: return recall(b, c, user);
	}
	if (X.mat) {                                    /* what a matrix in X can do */
		if (i == KEY1(K_INV)) {
			v = N1; m = X.mat;
			if (C.mat[m].rows != C.mat[m].cols || !C.mat[m].rows) return 11;
			lift(); Y = N1; n = matrix_op(K_DIV);
			if (n != OK) drop();
			return n;
		}
		if (i == KEY2(K_F, K_ADD)) return partition(true);
		if (i == KEY2(K_G, K_ADD)) return partition(false);
	} else {
		if (CPLX && (n = complex_fn(i)) != -2) return n;
		if ((n = real_fn(i)) != -2) return n;
	}
	if (a == K_F) switch (b) {
	case 1:                                         /* to rectangular */
		if (X.mat || Y.mat) return 1;
		n_sincos(Y, C.unit, &z.im, &z.re);
		v = X; Y = n_round(n_mul(v, z.im)); X = n_round(n_mul(v, z.re));
		return OK;
	case 4: CK(reg(c, &at, &m)); if (m && X.mat) return 1; v = *at; *at = X; X = v; return OK;
	case 5: case 6: return loop(c, b == 5);
	case 7: case 8: case 9: CK(index_digit(c, &n)); C.mode = (uint8_t)(b - 7); C.digits = (uint8_t)(n > 9 ? 9 : n); return OK;
	case K_DIV: case K_MUL:
		if (c != K_TAN && !(line = find(c))) return 4;
		if (kbd) fresh();
		return b == K_DIV ? solve_begin(line, kbd) : integ_begin(line, kbd);
	case K_CHS: return matrix_fn(c);
	case K_SST: return OK;                          /* LBL */
	case K_SIN:                                     /* DIM */
		if (X.mat || (c != K_COS && Y.mat)) return 1;
		n = n_toint(n_abs(X));
		if (c == K_COS) {
			if (n < 1) n = 1;
			if (calc_used() - C.dd + n > MAXREG) return 10;
			memmove(&C.el[n + 1], &C.el[C.dd + 1], (size_t)(calc_used() - C.dd - 1) * sizeof(num));
			for (m = C.dd + 1; m <= n; m++) C.el[m] = N0;
			C.dd = (int16_t)n;
			return OK;
		}
		m = c == K_TAN ? C.I.mat : c - 10; line = n_toint(n_abs(Y));
		if (!m) return 11;
		if (n > MAXREG || line > MAXREG || n * line > MAXREG) return 10;
		if (!n || !line) n = line = 0;
		return resize(m, line, n);
	case K_TAN:                                     /* I: Y + i X */
		if (X.mat || Y.mat) return 1;
		if (!CPLX) { CPLX = true; memset(C.im, 0, sizeof C.im); C.lxi = N0; }
		v = X; drop(); C.im[0] = v;
		return OK;
	case K_EEX: C.result = (uint8_t)(c - 10); return OK;
	case K_SUB:                                     /* Re-Im */
		if (X.mat) return 1;
		if (!CPLX) { CPLX = true; memset(C.im, 0, sizeof C.im); C.lxi = N0; }
		v = X; X = C.im[0]; C.im[0] = v;
		return OK;
	case K_RS: return OK;                           /* PSE: calc_step sees to it */
	case K_GSB: if (C.dd < 7) return 3; for (n = 2; n < 8; n++) C.el[n] = N0; for (n = 0; n < 4; n++) C.st[n] = C.im[n] = N0; return OK;
	case K_XY: for (n = 0; n <= C.dd; n++) C.el[n] = N0; C.I = N0; return OK;
	case K_ENT: C.seed = (C.seed * 1574352261u + 1017980433u) % 10000000000ull; push(n_make(1, C.seed, -10)); return OK;
	case K_ADD: return choose(true);
	case K_DOT: return stats(3);
	case K_SIGMA: return stats(2);
	}
	if (a == K_G) switch (b) {
	case 0: return stats(0);
	case 1:                                         /* to polar */
		if (X.mat || Y.mat) return 1;
		v = n_round(n_hypot(X, Y)); Y = n_round(n_from_rad(n_atan2(Y, X), C.unit)); X = v;
		return OK;
	case 4: case 5: case 6:
		CK(index_digit(c, &n));
		if (n > 9) return 6;
		if (b == 6) { if (!C.flag[n] && C.run) C.pc++; return OK; }
		if (n == 8 && C.flag[8] != (b == 4)) memset(C.im, 0, sizeof C.im), C.lxi = N0;
		C.flag[n] = b == 4;
		return OK;
	case 7: case 8: case 9: C.unit = (uint8_t)(b - 7); return OK;
	case K_POW:                                     /* % */
		if (X.mat || Y.mat) return 1;
		setx(n_divi(n_mul(X, Y), 100));
		return OK;
	case K_INV:                                     /* delta % */
		if (X.mat || Y.mat) return 1;
		if (!Y.s) return 0;
		setx(n_div(n_mul(n_sub(X, Y), n_int(100)), Y));
		return OK;
	case K_DIV: case K_MUL: case K_SUB:
		n = test(b == K_DIV ? 10 : b == K_MUL ? 11 : c);
		if (n < 0) return 1;
		if (!n && C.run) C.pc++;
		return OK;
	case K_EEX: push(n_round(NPI)); return OK;
	case K_GSB: if (kbd) { fresh(); C.pc = 0; return OK; } return back();
	case K_RDN: v = T; z.re = C.im[3]; memmove(C.st + 1, C.st, 3 * sizeof(num)); memmove(C.im + 1, C.im, 3 * sizeof(num)); X = v; C.im[0] = z.re; return OK;
	case K_BSP: X = N0; return OK;
	case K_ENT: push(C.lx); if (CPLX) C.im[0] = C.lxi; return OK;
	case K_ADD: return choose(false);
	case K_DOT: return stats(1);
	case K_SIGMA: return sigma(-1);
	}
	return X.mat ? 1 : 0;
}

/* ---- typing a number ---- */
static num entered(void)
{
	struct entry *e = &C.in; uint64_t m = 0; int i, x = e->e;
	for (i = 0; i < e->n; i++) m = m * 10 + (unsigned)(e->d[i] - '0');
	return n_round(n_make(e->neg ? -1 : 1, m, (e->eneg ? -x : x) - e->after));
}
static bool digit(int k)                                /* a digit, the point, EEX or CHS while typing. false: something else */
{
	struct entry *e = &C.in;
	if (k > 9 && k != K_DOT && k != K_EEX && (k != K_CHS || !e->on)) return false;
	if (!e->on) {
		nl = C.nolift; imc = C.imclear;
		push(N0);
		C.nolift = C.imclear = false;
		memset(e, 0, sizeof *e);
		e->on = true;
	}
	if (k <= 9) {
		int i = 0;
		while (i < e->n && e->d[i] == '0') i++;
		if (e->eex) e->e = (uint8_t)(e->e % 10 * 10 + k);
		else if (e->n - i < 10 && e->n < (int)sizeof e->d) { e->d[e->n++] = (char)('0' + k); if (e->point) e->after++; }
	} else if (k == K_DOT) { if (!e->eex) e->point = true; }
	else if (k == K_CHS) { if (e->eex) e->eneg = !e->eneg; else e->neg = !e->neg; }
	else if (!e->eex) { if (!entered().s) { e->n = 1; e->d[0] = '1'; e->after = 0; e->point = false; } e->eex = true; }
	X = entered();
	return true;
}
void calc_backspace(void)
{
	struct entry *e = &C.in;
	if (C.err != OK) { C.err = OK; return; }
	if (C.flag[9]) { C.flag[9] = false; return; }
	if (e->on) {
		if (e->eex) { if (e->e) e->e /= 10; else if (e->eneg) e->eneg = false; else e->eex = false; }
		else if (e->point && !e->after) e->point = false;
		else if (e->n) { e->n--; if (e->after) e->after--; }
		if (e->n || e->point) { X = entered(); return; }
	}
	e->on = false;
	X = N0;
	C.nolift = true; C.imclear = false;
}

/* ---- running ---- */
static int perform(ins i)
{
	num x = X, xi = C.im[0]; int e, a = (int)(i & 255), b = (int)(i >> 8 & 255); bool neutral, was = C.nolift;
	if (b == 255 && digit(a)) return OK;
	C.in.on = false;
	nl = C.nolift; imc = C.imclear;
	/* keys that leave it as it was whether the next number lifts the stack */
	neutral = (a == K_RS && b == 255) || (a == K_F && ((b >= 7 && b <= 9) || b == K_RS || b == K_XY)) || (a == K_G && b >= 7 && b <= 9);
	if (!neutral) C.nolift = false;
	n_over = false;
	e = exec(i);
	if (e != OK) { C.nolift = was; return e; }
	if (n_over) C.flag[9] = true;
	if (!keeps_lastx(i)) { C.lx = x; C.lxi = xi; }
	if (!neutral) C.imclear = false;
	if (i == KEY1(K_ENT) || i == KEY1(K_SIGMA) || i == KEY2(K_G, K_SIGMA)) C.nolift = C.imclear = true;
	if (i == KEY2(K_G, K_BSP)) C.nolift = true;
	return OK;
}
static void failed(int e) { C.err = (int16_t)e; C.run = false; C.so.on = C.in_.on = false; C.nret = 0; }
void calc_do(ins i)
{
	int e;
	if (C.err != OK) { C.err = OK; return; }        /* the key after an error only clears it */
	e = perform(i);
	if (e != OK) failed(e);
}
void calc_start(void) { calc_do(KEY1(K_RS)); }
void calc_stop(void) { C.run = false; C.in.on = false; }
int calc_step(void)
{
	int e, at; ins i;
	if (!C.run) return STEP_STOP;
	if (C.pc < 1) C.pc = 1;
	at = C.pc;
	if (at > C.lines) { C.in.on = false; i = 0; e = back(); }                /* the end of the program is a RTN */
	else { i = C.prog[C.pc++]; e = perform(i); }
	if (e != OK) { C.pc = (int16_t)(at > C.lines ? 0 : at); failed(e); return STEP_STOP; }
	if (!C.run) { C.in.on = false; return STEP_STOP; }
	return i == KEY2(K_F, K_RS) ? STEP_PAUSE : STEP_MORE;
}
bool calc_goto(int line) { C.in.on = false; if (line < 0 || line > C.lines) return false; C.pc = (int16_t)line; fresh(); return true; }
bool calc_insert(ins i)
{
	if (C.lines == MAXLINES) return false;
	if (C.pc > C.lines) C.pc = C.lines;
	memmove(&C.prog[C.pc + 2], &C.prog[C.pc + 1], (size_t)(C.lines - C.pc) * sizeof(ins));
	C.prog[++C.pc] = i;
	C.lines++;
	fresh();
	return true;
}
void calc_delete(void)
{
	if (C.pc < 1 || C.pc > C.lines) return;
	memmove(&C.prog[C.pc], &C.prog[C.pc + 1], (size_t)(C.lines - C.pc) * sizeof(ins));
	C.lines--; C.pc--;
	fresh();
}

/* ---- which key sequences exist ---- */
enum { DIGIT = 1, LABEL = 2, INDEX = 4, INDIRECT = 8, LETTER = 16, TRIG = 32 };        /* LABEL: 0-9, .0-.9, A-E */
static int argument(int a, int b)                       /* what may follow a, or a b (b = 255: only a) */
{
	if (b == 255) return a == K_GTO || a == K_GSB ? LABEL | INDEX : a == K_STO || a == K_RCL ? LABEL | INDEX | INDIRECT : 0;
	if (a == K_F) switch (b) {
	case 4: case 5: case 6: return LABEL | INDEX | INDIRECT;
	case 7: case 8: case 9: return DIGIT | INDEX;
	case K_DIV: case K_MUL: case K_SST: return LABEL;
	case K_CHS: return DIGIT;
	case K_GTO: return TRIG;
	case K_SIN: return LETTER | INDEX | INDIRECT;
	case K_EEX: return LETTER;
	}
	if (a == K_G) return b >= 4 && b <= 6 ? DIGIT | INDEX : b == K_GTO ? TRIG : b == K_SUB ? DIGIT : 0;
	if (a == K_STO || a == K_RCL) {
		if (is_op(b)) return LABEL | INDEX | INDIRECT;
		if (b == K_CHS) return LETTER;
		if (b == K_G) return LETTER | INDIRECT;
		if (a == K_RCL && b == K_SIN) return LETTER | INDEX | INDIRECT;
	}
	return 0;
}
static bool fits(int k, int set)
{
	if (k <= 9) return set & (DIGIT | LABEL);
	if (k >= 50 && k <= 59) return set & LABEL;
	if (k >= 11 && k <= 15) return set & (LABEL | LETTER);
	return (k == K_TAN && set & (INDEX | TRIG)) || (k == K_COS && set & (INDIRECT | TRIG)) || (k == K_SIN && set & TRIG);
}
int calc_seq(const uint8_t *k, int n)
{
	static const uint8_t f[] = { 0, 1, 2, 3, K_TAN, K_SUB, K_RS, K_GSB, K_XY, K_ENT, K_ADD, K_STO, K_DOT, K_SIGMA };
	static const uint8_t g[] = { 0, 1, 2, 3, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, K_MUL, K_SIN, K_COS, K_TAN, K_EEX, K_GSB, K_RDN, K_XY, K_BSP, K_ENT,
		K_ADD, K_STO, K_DOT, K_SIGMA };
	int a = k[0], b = n > 1 ? k[1] : 255, set = argument(a, 255);
	if (n == 1) {
		if (a == K_SST || a == K_BSP || a == K_ON) return SEQ_DO;
		if (a == K_F || a == K_G || set) return SEQ_MORE;
		return a <= 16 || (a >= 20 && a <= 26) || (a >= 30 && a <= 36) || a == K_ADD || a == K_DOT || a == K_SIGMA ? SEQ_KEY : SEQ_BAD;
	}
	if (n == 2) {
		if (fits(b, set)) return SEQ_KEY;
		if (b == K_DOT && set & LABEL) return SEQ_MORE;
		if (argument(a, b)) return SEQ_MORE;
		if (a == K_F && (b == K_RDN || b == K_BSP || b == K_RCL || b == K_COS)) return SEQ_DO;
		if (a == K_G && (b == K_SST || b == K_RS || b == K_RCL)) return SEQ_DO;
		if ((a == K_STO || a == K_RCL) && (b == K_EEX || b == K_ENT || (a == K_RCL && b == K_SIGMA))) return SEQ_KEY;
		if (a == K_F && memchr(f, b, sizeof f)) return SEQ_KEY;
		if (a == K_G && memchr(g, b, sizeof g)) return SEQ_KEY;
		return SEQ_BAD;
	}
	set = argument(a, b);
	if (fits(k[2], set)) return SEQ_KEY;
	return n == 3 && k[2] == K_DOT && set & LABEL ? SEQ_MORE : SEQ_BAD;
}

/* ---- the display ---- */
static char *put_digits(char *o, num a, int whole_n, int after)         /* the first digits of a.m with a point and commas */
{
	uint64_t m = a.m, u = 100000000000000000ull; int i;
	for (i = 0; i < whole_n; i++) {
		if (i && (whole_n - i) % 3 == 0) *o++ = ',';
		*o++ = (char)('0' + (u ? m / u : 0));
		if (u) { m %= u; u /= 10; }
	}
	*o++ = '.';
	for (i = 0; i < after; i++) { *o++ = (char)('0' + (u ? m / u : 0)); if (u) { m %= u; u /= 10; } }
	return o;
}
void calc_number(char *o, num a)
{
	num r; int n = C.digits, e, w = 1, i;
	if (a.mat) {
		struct matrix *m = &C.mat[a.mat];
		*o++ = (char)('@' + a.mat);
		*o++ = ' '; *o++ = m->lu ? '-' : ' '; *o++ = m->lu ? '-' : ' '; *o++ = ' ';
		for (i = 0; i < 2; i++) { int v = i ? m->cols : m->rows; *o++ = v > 99 ? (char)('0' + v / 100) : ' '; *o++ = v > 9 ? (char)('0' + v / 10 % 10) : ' '; *o++ = (char)('0' + v % 10); }
		*o = 0;
		return;
	}
	if (a.s < 0) *o++ = '-';
	if (C.mode == FIX) {
		if (!a.s) { *o++ = '0'; *o++ = '.'; for (i = 0; i < n; i++) *o++ = '0'; *o = 0; return; }
		if (a.e >= 0) { if (a.e + n > 9) n = 9 - a.e; r = n_digits(a, a.e + 1 + n); } else r = rnd(a);
		if (r.s && r.e <= 9) {
			if (r.e >= 0) { if (r.e + n > 9) n = 9 - r.e; o = put_digits(o, r, r.e + 1, n); }
			else { *o++ = '0'; *o++ = '.'; for (i = 1; i < -r.e && i <= n; i++) *o++ = '0'; o = put_digits(o, r, 0, n + r.e + 1); }
			/* put_digits writes the point even with nothing before it */
			if (r.e < 0) { char *p = o - (n + r.e + 1); for (i = 0; i < n + r.e + 1; i++) p[i - 1] = p[i]; o--; }
			*o = 0;
			return;
		}
		n = C.digits;
	}
	r = n_digits(a, n + 1);
	if (r.s && r.e > 99) { r = a; r.m = 999999999900000000ull; r.e = 99; }           /* 9.9999 99 rather than 1.0000 100 */
	e = r.s ? r.e : 0;
	if (C.mode == ENG && r.s) { w = (e + 300) % 3; e -= w; w++; n = n + 1 - w; if (n < 0) n = 0; }
	o = put_digits(o, r, w, n);
	*o++ = ' ';
	*o++ = e < 0 ? '-' : ' ';
	if (e < 0) e = -e;
	*o++ = (char)('0' + e / 10); *o++ = (char)('0' + e % 10);
	*o = 0;
}
void calc_display(char *o)
{
	struct entry *e = &C.in; int i, w;
	if (C.err != OK) { memcpy(o, "Error ", 6); o += 6; if (C.err > 9) *o++ = '1'; *o++ = (char)('0' + C.err % 10); *o = 0; return; }
	if (!e->on) { calc_number(o, X); return; }
	if (e->neg) *o++ = '-';
	w = e->n - e->after;
	for (i = 0; i < e->n; i++) {
		if (i == w) *o++ = '.';
		else if (i && i < w && (w - i) % 3 == 0) *o++ = ',';
		*o++ = e->d[i];
	}
	if (e->point && !e->after) *o++ = '.';
	if (e->eex) { *o++ = ' '; *o++ = e->eneg ? '-' : ' '; *o++ = (char)('0' + e->e / 10); *o++ = (char)('0' + e->e % 10); }
	*o = 0;
}
/* adds a key to the ones pressed so far. ".3" becomes one key. f and g inside a longer sequence (STO f I) mean nothing */
int calc_key(uint8_t *k, int *n, int key)
{
	if (*n == 1 && (k[0] == K_F || k[0] == K_G) && (key == K_F || key == K_G)) *n = 0;
	else if (*n && (key == K_F || (key == K_G && !(*n == 1 && (k[0] == K_STO || k[0] == K_RCL))))) return SEQ_MORE;
	if (*n > 1 && k[*n - 1] == K_DOT && key <= 9) k[*n - 1] = (uint8_t)(50 + key);
	else if (*n < 4) k[(*n)++] = (uint8_t)key;
	return calc_seq(k, *n);
}
ins calc_pack(const uint8_t *k, int n) { return n == 1 ? KEY1(k[0]) : n == 2 ? KEY2(k[0], k[1]) : KEY3(k[0], k[1], k[2]); }
bool calc_user(ins i)                                   /* does USER mode make this one move on to the next element? */
{
	int b = (int)(i >> 8 & 255);
	return ((i & 255) == K_STO || (i & 255) == K_RCL) && i >> 16 == 255 && ((b >= 11 && b <= 15) || b == K_COS);
}

/* ---- the keyboard ---- */
static void single(void)                                /* SST */
{
	if (!C.lines) return;
	if (C.pc < 1) C.pc = 1;
	C.run = true;
	calc_step();
	C.run = false;
	C.in.on = C.in.on && C.err == OK;
	if (C.pc > C.lines) C.pc = 0;
}
int calc_press(int key)
{
	int r, n = C.seqn; ins i;
	if (C.err != OK) { C.err = OK; C.seqn = 0; return PRESS_OK; }
	if (n == 1 && key == C.seq[0] && (key == K_F || key == K_G)) { C.seqn = 0; return PRESS_OK; }         /* f f: pressed by mistake */
	if (n == 2 && C.seq[0] == K_GTO && C.seq[1] == K_CHS) {         /* GTO CHS nnn */
		if (key > 9) { C.seqn = 0; return key == K_BSP ? PRESS_OK : PRESS_BAD; }
		C.line = (int16_t)(C.line * 10 + key);
		if (++C.lined < 3) return PRESS_OK;
		C.seqn = 0;
		if (!calc_goto(C.line)) C.err = 4;
		return PRESS_OK;
	}
	if (n == 0 && C.user && key >= 11 && key <= 15) { C.seq[0] = K_GSB; C.seqn = 1; }
	else if (n == 1 && C.seq[0] == K_F && key >= 11 && key <= 15) { if (C.user) C.seqn = 0; else C.seq[0] = K_GSB; }
	else if (n == 1 && C.seq[0] == K_GTO && key == K_CHS) { C.seq[1] = K_CHS; C.seqn = 2; C.line = C.lined = 0; return PRESS_OK; }
	r = calc_key(C.seq, &C.seqn, key);
	if (r == SEQ_MORE) return PRESS_OK;
	n = C.seqn; C.seqn = 0;
	if (r == SEQ_BAD) return n > 1 && key == K_BSP ? PRESS_OK : PRESS_BAD;
	i = calc_pack(C.seq, n);
	if (r == SEQ_KEY) {
		if (C.user && calc_user(i)) i |= USER_BIT;
		if (!C.prgm) { calc_do(i); return PRESS_OK; }
		return calc_insert(i) ? PRESS_OK : PRESS_FULL;
	}
	switch (i) {
	case KEY1(K_BSP): if (C.prgm) calc_delete(); else calc_backspace(); break;
	case KEY1(K_SST): if (C.prgm) C.pc = C.pc < C.lines ? C.pc + 1 : 0; else single(); break;
	case KEY2(K_G, K_SST): C.in.on = false; C.pc = C.pc > 0 ? C.pc - 1 : C.lines; break;
	case KEY2(K_G, K_RS): C.prgm = !C.prgm; C.in.on = false; break;
	case KEY2(K_F, K_RDN): if (C.prgm) C.lines = 0; calc_goto(0); break;
	case KEY2(K_F, K_BSP): return PRESS_MANTISSA;
	case KEY2(K_F, K_RCL): C.user = !C.user; break;
	case KEY2(K_F, K_COS): return PRESS_IMAGINARY;
	case KEY2(K_G, K_RCL): return PRESS_MEM;
	default: return PRESS_ON;
	}
	return PRESS_OK;
}
