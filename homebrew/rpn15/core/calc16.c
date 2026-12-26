/* calc16.c - see calc16.h. The numbers after "Error" are the 16C's own: 0 math, 1 digit out of range, 2 word size or bit number, 3 register,
 * 4 label or line, 5 too many subroutines, 6 not a floating point number. */
#include "calc16.h"
#include <string.h>

struct calc16 J;
#define X J.st[0]
#define Y J.st[1]
#define Z J.st[2]
#define T J.st[3]
#define CARRY J.flag[4]
#define RANGE J.flag[5]
#define OK NO_ERR
#define IDLE (-2)                       /* a key that does nothing in this mode: it doesn't even end the number being typed */
#define CK(e) do { int e_ = (e); if (e_ != OK) return e_; } while (0)

void calc16_reset(void)
{
	memset(&J, 0, sizeof J);
	J.ws = 16; J.sign = TWOS; J.base = 16; J.err = OK;
}

/* ---- words ---- */
static uint64_t ones(int n) { return n >= 64 ? ~0ull : n <= 0 ? 0 : (1ull << n) - 1; }
static uint64_t mask(void) { return ones(J.ws); }
static uint64_t top(void) { return 1ull << (J.ws - 1); }
static bool minus(uint64_t v) { return J.sign != UNSIGNED && v & top(); }
static uint64_t size(uint64_t v) { return !minus(v) ? v : J.sign == ONES ? ~v & mask() : -v & mask(); }        /* without the sign */
static uint64_t word(bool neg, uint64_t m) { return (neg ? J.sign == ONES ? ~m : -m : m) & mask(); }
static bool is_zero(uint64_t v) { return !size(v); }                    /* 1's complement has a second zero, -0 */
static int compare(uint64_t a, uint64_t b)
{
	uint64_t s = size(a), t = size(b); bool n = minus(a) && s, m = minus(b) && t;
	if (n != m) return n ? -1 : 1;
	return s == t ? 0 : (s < t) != n ? -1 : 1;
}

/* ---- floating point: the 56 bits of a register are sign (0 or 9), 10 digits, and the exponent as 3 digits, 999 = -1 ---- */
static num to_num(uint64_t w)
{
	int i, e = 0; uint64_t m = 0;
	for (i = 12; i >= 3; i--) m = m * 10 + (w >> (4 * i) & 15);
	for (i = 2; i >= 0; i--) e = e * 10 + (int)(w >> (4 * i) & 15);
	if (e >= 500) e -= 1000;
	return n_make(w >> 52 & 15 ? -1 : 1, m, e - 9);
}
static uint64_t from_num(num a)
{
	uint64_t w = 0, m; int i, e;
	a = n_round(a);
	if (!a.s) return 0;
	m = a.m / 100000000ull;
	e = a.e < 0 ? a.e + 1000 : a.e;
	for (i = 0; i < 3; i++) { w |= (uint64_t)(e % 10) << (4 * i); e /= 10; }
	for (i = 3; i < 13; i++) { w |= m % 10 << (4 * i); m /= 10; }
	return a.s < 0 ? w | 9ull << 52 : w;
}
static bool is_num(uint64_t w)
{
	int i;
	for (i = 0; i < 14; i++) if ((w >> (4 * i) & 15) > 9) return false;
	return !(w >> 56) && (w >> 52 == 0 || w >> 52 == 9) && ((w >> 8 & 15) == 0 || (w >> 8 & 15) == 9);
}
/* a long whole number for the conversions, which are exact */
#define BIG 44
static uint32_t big[BIG];
static void big_set(uint64_t v) { memset(big, 0, sizeof big); big[0] = (uint32_t)v; big[1] = (uint32_t)(v >> 32); }
static void big_mul(uint32_t k) { uint64_t c = 0; int i; for (i = 0; i < BIG; i++) { c += (uint64_t)big[i] * k; big[i] = (uint32_t)c; c >>= 32; } }
static uint32_t big_div(uint32_t k)
{
	uint32_t r = 0; int i;                          /* k is small: 16 bits at a time needs no 64-bit division */
	for (i = BIG - 1; i >= 0; i--) {
		uint32_t h = r << 16 | big[i] >> 16, l;
		r = h % k; l = r << 16 | (big[i] & 0xffff); r = l % k;
		big[i] = h / k << 16 | l / k;
	}
	return r;
}
static int big_bits(void) { int i, n; for (i = BIG - 1; i >= 0 && !big[i]; i--) ; if (i < 0) return 0; for (n = 32; !(big[i] >> (n - 1)); n--) ; return i * 32 + n; }
static uint32_t big_at(int bit)                         /* 32 bits from this one up */
{
	int i = bit >> 5, s = bit & 31;
	return s ? big[i] >> s | (i + 1 < BIG ? big[i + 1] << (32 - s) : 0) : big[i];
}
static num scale(bool neg, uint64_t m, int x)           /* m * 2^x to 10 digits */
{
	int e = 0; uint64_t v;
	if (!m) return N0;
	if (x > 400) x = 400;
	if (x < -480) return N0;
	big_set(m);
	for (; x > 0; x -= x > 15 ? 15 : x) big_mul(1u << (x > 15 ? 15 : x));
	for (; x < 0; x++) { big_mul(5); e--; }
	while (big_bits() > 60) { big_div(10); e++; }           /* rounding goes half up, so what is lost here makes no difference */
	v = (uint64_t)big[1] << 32 | big[0];
	return n_round(n_make(neg ? -1 : 1, v, e));
}

/* ---- registers ---- */
static int per_register(void) { return (J.ws + 3) / 4; }
static int room(void) { return NIBBLES - (J.lines + 6) / 7 * 14; }       /* a program takes memory 7 lines at a time */
int calc16_registers(void) { return room() / per_register(); }
static int reg_get(int r, uint64_t *v)
{
	int n = per_register(), i;
	if (r >= calc16_registers()) return 3;
	for (*v = 0, i = n; i--; ) *v = *v << 4 | J.nib[r * n + i];
	*v &= mask();
	return J.flt && !is_num(*v) ? 6 : OK;
}
static int reg_put(int r, uint64_t v)
{
	int n = per_register(), i;
	if (r >= calc16_registers()) return 3;
	for (i = 0; i < n; i++, v >>= 4) J.nib[r * n + i] = v & 15;
	return OK;
}
static struct wide widen(uint64_t v) { struct wide w = { v, 0 }; if (!J.flt && minus(v)) { w.lo |= ~mask(); w.hi = 15; } return w; }
static int index_get(uint64_t *v) { *v = J.I.lo & mask(); return J.flt && !is_num(*v) ? 6 : OK; }
static int index_value(int *n)                          /* the size of I: a register or a label. Anything too large is 9999 */
{
	struct wide w = J.I; uint64_t v;
	*n = 9999;
	if (J.flt) { CK(index_get(&v)); *n = n_toint(n_abs(to_num(v))); if (*n > 9999) *n = 9999; return OK; }
	if (J.sign != UNSIGNED && w.hi & 8) { w.lo = ~w.lo; w.hi = ~w.hi & 15; if (J.sign == TWOS && !++w.lo) w.hi = (w.hi + 1) & 15; }
	if (!w.hi && w.lo < 9999) *n = (int)w.lo;
	return OK;
}
static int index_step(int by, bool *zero)               /* ISZ, DSZ */
{
	uint64_t v;
	if (J.flt) {
		CK(index_get(&v));
		v = from_num(n_add(to_num(v), n_int(by)));
		J.I.lo = v; J.I.hi = 0; *zero = !v;
		return OK;
	}
	if (by > 0) { if (!++J.I.lo) J.I.hi = (J.I.hi + 1) & 15; if (J.sign == ONES && !J.I.lo && !J.I.hi) J.I.lo = 1; }
	else {
		bool was = !J.I.lo && !J.I.hi;
		if (!J.I.lo--) J.I.hi = (J.I.hi - 1) & 15;
		if (J.sign == ONES && was) J.I.lo--;
	}
	*zero = (!J.I.lo && !J.I.hi) || (J.sign == ONES && !~J.I.lo && J.I.hi == 15);
	return OK;
}

/* ---- stack ---- */
static void lift(void) { T = Z; Z = Y; Y = X; }
static void drop(void) { X = Y; Y = Z; Z = T; }
static void push(uint64_t v) { if (!J.nolift) lift(); X = v; }
static void result2(uint64_t v) { drop(); X = v; }

/* ---- arithmetic ---- */
struct two { uint64_t hi, lo; };
static struct two mul64(uint64_t a, uint64_t b)
{
	uint64_t al = (uint32_t)a, ah = a >> 32, bl = (uint32_t)b, bh = b >> 32, m, k; struct two r;
	m = al * bl; r.lo = (uint32_t)m;
	k = ah * bl + (m >> 32); m = al * bh + (uint32_t)k;
	r.lo |= m << 32; r.hi = ah * bh + (k >> 32) + (m >> 32);
	return r;
}
static struct two div128(struct two a, uint64_t d, uint64_t *rem)
{
	uint64_t r = 0; int i; struct two q = { 0, 0 };
	for (i = 127; i >= 0; i--) {
		bool out = r >> 63;
		r = r << 1 | ((i > 63 ? a.hi >> (i - 64) : a.lo >> i) & 1);
		if (out || r >= d) { r -= d; if (i > 63) q.hi |= 1ull << (i - 64); else q.lo |= 1ull << i; }
	}
	*rem = r;
	return q;
}
static int whole(int op)
{
	uint64_t a = Y, b = X, r, m = mask(); bool na = minus(a), nb = minus(b), neg = na != nb; struct two p;
	switch (op) {
	case J_ADD:
		r = (a + b) & m; CARRY = r < a || (J.ws == 64 ? a + b < a : (a + b) >> J.ws != 0);
		if (CARRY && J.sign == ONES) r = (r + 1) & m;
		RANGE = J.sign == UNSIGNED ? CARRY : na == nb && minus(r) != na;
		break;
	case J_SUB:
		r = (a - b) & m; CARRY = b > a;
		if (CARRY && J.sign == ONES) r = (r - 1) & m;
		RANGE = J.sign == UNSIGNED ? CARRY : na != nb && minus(r) != na;
		break;
	case J_MUL:
		p = mul64(size(a), size(b));
		m = J.sign == UNSIGNED ? m : m >> 1;            /* what is too large loses its upper bits and keeps its sign */
		RANGE = p.hi || p.lo > (neg && J.sign == TWOS ? m + 1 : m);
		if (J.sign == UNSIGNED) r = p.lo & m;
		else { r = word(neg, p.lo) & m; if (neg && (p.hi || p.lo || J.sign == ONES)) r |= top(); }
		break;
	default:
		if (!size(b)) return 0;
		r = size(a) / size(b); CARRY = size(a) % size(b) != 0;
		RANGE = J.sign == TWOS && !neg && r == top();
		r = word(neg, r);
	}
	result2(r);
	return OK;
}
static uint64_t keep(num a) { uint64_t w = from_num(a); RANGE = n_over; return w; }
static int decimal(int op)
{
	num a = to_num(Y), b = to_num(X);
	if (op == J_DIV && !b.s) return 0;
	n_over = false;
	result2(keep(op == J_ADD ? n_add(a, b) : op == J_SUB ? n_sub(a, b) : op == J_MUL ? n_mul(a, b) : n_div(a, b)));
	return OK;
}
static struct two negate(struct two v)                  /* of a double word */
{
	uint64_t m = mask();
	v.lo = ~v.lo & m; v.hi = ~v.hi & m;
	if (J.sign == TWOS) { v.lo = (v.lo + 1) & m; if (!v.lo) v.hi = (v.hi + 1) & m; }
	return v;
}
static int twice(int op)                                /* the three with double words: DBL x, DBL / (10), DBLR (9) */
{
	struct two v; uint64_t r, d = size(X); bool neg, nx = minus(X), ny; int w = J.ws;
	if (op == J_MUL) {
		neg = minus(Y) != nx;
		v = mul64(size(Y), d);
		if (w < 64) { v.hi = v.hi << (64 - w) | v.lo >> w; v.lo &= mask(); }
		if (neg) v = negate(v);
		X = v.hi; Y = v.lo;
		RANGE = false;
		return OK;
	}
	if (!d) return 0;
	v.hi = Y; v.lo = Z; ny = minus(Y); neg = ny != nx;
	if (ny) v = negate(v);
	if (w < 64) { v.lo |= v.hi << w; v.hi >>= 64 - w; }
	v = div128(v, d, &r);
	if (v.hi) return 0;
	if (op == J_DIV && (J.sign == UNSIGNED ? v.lo > mask() : v.lo > (mask() >> 1) + (neg && J.sign == TWOS))) return 0;
	drop(); drop();
	X = op == J_DIV ? word(neg, v.lo) : word(ny, r);
	if (op == J_DIV) { CARRY = r != 0; RANGE = false; }
	return OK;
}
/* ---- bits ---- */
static int count_bits(uint64_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
static uint64_t shift1(uint64_t v, int key, bool g)     /* the keys A-D: SL SR RL RR, and with g: - ASR RLC RRC */
{
	bool hi = v >> (J.ws - 1) & 1, lo = v & 1, c = CARRY;
	switch (key) {
	case 11: CARRY = hi; return v << 1 & mask();
	case 12: CARRY = lo; return v >> 1 | (g && J.sign != UNSIGNED && hi ? top() : 0);
	case 13: CARRY = hi; return (v << 1 & mask()) | (g ? c : hi);
	default: CARRY = lo; return v >> 1 | ((g ? c : lo) ? top() : 0);
	}
}
static int square_root(void)
{
	uint64_t v = X, r = 0, b; num a;
	if (J.flt) { a = to_num(X); if (a.s < 0) return 0; X = from_num(n_sqrt(a)); return OK; }
	if (is_zero(v)) { CARRY = false; return OK; }
	if (minus(v)) return 0;
	for (b = 1ull << 31; b; b >>= 1) if ((r | b) * (r | b) <= v) r |= b;
	CARRY = r * r != v;
	X = r;
	return OK;
}

/* ---- between whole numbers and floating point ---- */
static void to_float(int digits)
{
	if (!J.flt) {
		uint64_t s = size(X); int x = s > 9999 ? 9999 : (int)s; num v;
		n_over = false;
		v = scale(minus(Y), size(Y), minus(X) ? -x : x);
		J.flt = true; J.ws = 56;
		X = from_num(v);
		RANGE = n_over;
		Y = Z = T = J.lx = 0;
		J.nolift = false;
	}
	J.digits = (uint8_t)digits;
}
static void to_whole(int base)
{
	num a; uint64_t v; int e, n; uint32_t m;
	J.base = (uint8_t)base;
	if (!J.flt) return;
	a = to_num(X);
	J.flt = false;
	lift();
	if (!a.s) { X = Y = 0; return; }
	e = a.e - 9; v = a.m / 100000000ull; n = 0;
	big_set(v);
	for (; e > 0; e--) big_mul(10);
	if (e < 0) {                                    /* times 2^n first, so that enough bits remain */
		for (; n < -e * 4 + 8; n += 15) big_mul(1u << 15);
		for (; e < 0; e++) big_div(10);
	}
	e = big_bits() - 32;
	if (e < 0) { for (; e < 0; e++) { big_mul(2); n++; } }
	m = big_at(e);
	if (e > 0 && big_at(e - 1) & 1 && !++m) { m = 0x80000000u; e++; }
	Y = word(a.s < 0 && J.sign != UNSIGNED, m);
	X = word(e < n && J.sign != UNSIGNED, (uint64_t)(e < n ? n - e : e - n));
}

/* ---- programs ---- */
static void fresh(void) { J.nret = 0; }
static int find(int label)                              /* from the next line on, round to the start. 0: none */
{
	int i, at = J.pc;
	for (i = 0; i < J.lines; i++, at++) {
		if (at < 1 || at > J.lines) at = 1;
		if (J.prog[at] == KEY3(J_G, J_GTO, label)) return at;
	}
	return 0;
}
static int target(int k, int *line)
{
	int n;
	if (k == J_SST) { CK(index_value(&n)); if (n > 15) return 4; k = n > 9 ? n + 1 : n; }
	*line = find(k);
	return *line ? OK : 4;
}
static void back(void)                                  /* RTN */
{
	if (J.nret) J.pc = J.ret[--J.nret];
	else { J.run = false; J.pc = 0; }
}
static void skip(void) { if (J.run) J.pc = J.pc < J.lines ? J.pc + 1 : 0; }

/* ---- one instruction ---- */
static int digit_of(int k) { return k <= 9 ? k : k >= 11 && k <= 16 ? k - 1 : -1; }
static int reg_of(int k) { return k >= 50 ? k - 50 + 16 : digit_of(k); }
static int need(int *n, int most)                       /* a number of bits in X, at most this many */
{
	uint64_t s = size(X);
	if (s > (uint64_t)most) return 2;
	*n = (int)s;
	return OK;
}
static void saved(void) { J.lx = X; }
static bool enabled(ins i)                              /* does this do anything in the mode the calculator is in? */
{
	int a = (int)(i & 255), b = (int)(i >> 8 & 255);
	if (J.flt) {
		if (a >= 11 && a <= 16) return false;
		if (a == J_F) return !(b == J_DIV || b == J_MUL || b == J_SUB || b == J_ADD || (b >= 11 && b <= 16) || (b >= 4 && b <= 9) || (b >= J_HEX && b <= J_BIN)
			|| b == J_STO);
		if (a == J_G) return !((b >= 11 && b <= 16) || b == 7 || b == 9 || b == J_DIV || b == J_MUL || b == J_STO || b == J_RCL);
		return true;
	}
	return !(a == J_DOT || (a == J_F && b == J_CHS) || (a == J_G && b == J_BIN));
}
static char *put_number(char *o, uint64_t v, int base);
static int exec(ins i)
{
	int a = (int)(i & 255), b = (int)(i >> 8 & 255), c = (int)(i >> 16 & 255), n, line; bool kbd = !J.run, z; uint64_t v, w; num d;
	switch (a) {
	case J_DIV: case J_MUL: case J_SUB: case J_ADD: v = X; CK(J.flt ? decimal(a) : whole(a)); J.lx = v; return OK;
	case J_GSB:
		CK(target(b, &line));
		if (kbd) { fresh(); J.run = true; }
		else { if (J.nret == 4) return 5; J.ret[J.nret++] = J.pc; }
		J.pc = (int16_t)line;
		return OK;
	case J_GTO: CK(target(b, &line)); if (kbd) fresh(); J.pc = (int16_t)line; return OK;
	case J_HEX: to_whole(16); return OK;
	case J_DEC: to_whole(10); return OK;
	case J_OCT: to_whole(8); return OK;
	case J_BIN: to_whole(2); return OK;
	case J_RS: J.run = false; return OK;
	case J_RDN: v = X; drop(); T = v; return OK;
	case J_XY: v = X; X = Y; Y = v; return OK;
	case J_ENT: lift(); return OK;
	case J_CHS:
		if (J.flt) { if (X) X ^= 9ull << 52; return OK; }
		saved();
		if (J.sign == ONES) { X = ~X & mask(); RANGE = false; }
		else { RANGE = J.sign == TWOS ? X == top() && X : X != 0; X = -X & mask(); }
		return OK;
	case J_STO:
		if (b == J_SST) { J.I = widen(X); return OK; }
		if (b == J_RS) CK(index_value(&n)); else n = reg_of(b);
		return reg_put(n, X);
	case J_RCL:
		if (b == J_SST) CK(index_get(&v));
		else { if (b == J_RS) CK(index_value(&n)); else n = reg_of(b); CK(reg_get(n, &v)); }
		push(v);
		return OK;
	}
	if (a == J_F) switch (b) {
	case 11: case 12: case 13: case 14: saved(); X = shift1(X, b, false); return OK;
	case 15: case 16:
		CK(need(&n, J.ws)); saved(); v = Y; z = CARRY;
		while (n--) { v = shift1(v, b - 2, false); z = CARRY; }
		CARRY = z; result2(v);
		return OK;
	case 7: CK(need(&n, J.ws)); saved(); X = ones(n) << (n ? J.ws - n : 0); return OK;
	case 8: CK(need(&n, J.ws)); saved(); X = ones(n); return OK;
	case 9:                                         /* RMD: with the sign of Y */
		if (!size(X)) return 0;
		saved(); result2(word(minus(Y), size(Y) % size(X)));
		return OK;
	case J_DIV: saved(); result2(X ^ Y); return OK;
	case J_MUL: saved(); result2(X & Y); return OK;
	case J_ADD: saved(); result2(X | Y); return OK;
	case J_SUB: saved(); X = ~X & mask(); return OK;
	case J_GSB: CK(index_value(&n)); CK(reg_get(n, &v)); CK(reg_put(n, X)); X = v; return OK;
	case J_GTO: CK(index_get(&v)); J.I = widen(X); X = v; return OK;
	case J_HEX: case J_DEC: case J_OCT: case J_BIN: return OK;
	case 4: case 5: case 6:
		CK(need(&n, J.ws - 1)); saved(); w = 1ull << n; drop();
		if (b == 4) X |= w; else if (b == 5) X &= ~w; else if (!(X & w)) skip();
		return OK;
	case J_XY: memset(J.nib, 0, sizeof J.nib); J.I.lo = 0; J.I.hi = 0; return OK;
	case J_ENT: J.off = (uint8_t)(c * 8); return OK;
	case 1: case 2: case 3: J.sign = (uint8_t)(b == 1 ? ONES : b == 2 ? TWOS : UNSIGNED); return OK;
	case J_STO:
		CK(need(&n, 64)); saved(); drop();
		J.ws = (uint8_t)(n ? n : 64);
		for (n = 0; n < 4; n++) J.st[n] &= mask();
		J.lx &= mask();
		return OK;
	case J_RCL: to_float(c == J_DOT ? SCI16 : c); return OK;
	}
	if (a == J_G) switch (b) {
	case 11:                                        /* LJ */
		saved(); v = X; lift();
		for (n = 0; v && !(v & top()); n++) v <<= 1;
		Y = v; X = (uint64_t)n & mask();
		return OK;
	case 12: case 13: case 14: saved(); X = shift1(X, b, true); return OK;
	case 15: case 16: CK(need(&n, J.ws + 1)); saved(); v = Y; while (n--) v = shift1(v, b - 2, true); result2(v); return OK;
	case 7: saved(); X = (uint64_t)count_bits(X) & mask(); return OK;
	case 8:
		saved();
		if (J.flt) { X &= ones(52); return OK; }
		RANGE = J.sign == TWOS && X == top(); X = size(X);
		return OK;
	case 9: case J_DIV: case J_MUL: v = X; CK(twice(b)); J.lx = v; return OK;
	case J_GSB: if (kbd) { fresh(); J.pc = 0; } else back(); return OK;
	case J_GTO: return OK;                          /* LBL */
	case J_HEX: case J_DEC: CK(index_step(b == J_HEX ? -1 : 1, &z)); if (z) skip(); return OK;
	case J_OCT: v = X; CK(square_root()); J.lx = v; return OK;
	case J_BIN: d = to_num(X); if (!d.s) return 0; saved(); n_over = false; X = keep(n_div(N1, d)); return OK;
	case 4: case 5: J.flag[c] = b == 4; return OK;
	case 6: if (!J.flag[c]) skip(); return OK;
	case J_RDN: v = T; T = Z; Z = Y; Y = X; X = v; return OK;
	case J_XY: return OK;                           /* PSE: calc16_step sees to it */
	case J_BSP: X = 0; return OK;
	case J_ENT: push(J.lx); return OK;
	case J_STO: if (J.off) J.off--; return OK;
	case J_RCL: if (J.off < 63) J.off++; return OK;
	default:                                        /* the eight tests */
		if (J.flt) { d = to_num(X); n = b == J_DOT || b == J_ADD || b == 2 || b == J_SUB ? d.s : n_cmp(d, to_num(Y)); }
		else n = b == J_DOT || b == J_ADD || b == 2 || b == J_SUB ? compare(X, 0) : compare(X, Y);
		z = b == 1 ? n <= 0 : b == 2 ? n < 0 : b == 3 || b == J_SUB ? n > 0 : b == 0 || b == J_DOT ? n != 0 : n == 0;
		if (!z) skip();
		return OK;
	}
	return IDLE;
}

/* ---- typing a number ---- */
static num entered(void)
{
	struct entry16 *e = &J.in; uint64_t m = 0; int i;
	for (i = 0; i < e->n; i++) m = m * 10 + (unsigned)(e->d[i] - '0');
	return n_make(e->neg ? -1 : 1, m, (e->eneg ? -e->e : e->e) - e->after);
}
static void begin(void)
{
	push(0);
	J.nolift = false;
	memset(&J.in, 0, sizeof J.in);
	J.in.on = true;
}
static int type_digit(int k)
{
	struct entry16 *e = &J.in; int v = digit_of(k); uint64_t m;
	if (J.flt) {
		if (!e->on) begin();
		if (e->eex) e->e = (uint8_t)(e->e % 10 * 10 + v);
		else if (e->n < 10) { e->d[e->n++] = (char)('0' + v); if (e->point) e->after++; }
		n_over = false;
		X = from_num(entered());
		if (n_over) e->on = false;
		return OK;
	}
	if (v >= J.base) return IDLE;
	if (!e->on) begin();
	m = (mask() - (uint64_t)v) / J.base;
	if ((uint64_t)v > mask() || X > m) return OK;
	X = X * J.base + (uint64_t)v;
	if (e->n < 64) e->n++;
	return OK;
}
static void clear_x(void) { X = 0; J.in.on = false; J.nolift = true; }
static void backspace(void)
{
	struct entry16 *e = &J.in;
	if (!e->on) { clear_x(); return; }
	if (!J.flt) { X /= J.base; e->n--; if (!e->n || (!X && J.flag[3])) clear_x(); return; }
	if (e->eex) { if (e->e > 9) e->e /= 10; else if (e->e) e->e = 0; else if (e->eneg) e->eneg = false; else e->eex = false; }
	else if (e->point && !e->after) e->point = false;
	else if (e->n) { e->n--; if (e->after) e->after--; }
	if (!e->n && !e->point) { clear_x(); return; }
	X = from_num(entered());
}

/* ---- running ---- */
static bool still(ins i)                                /* leaves it as it was whether the next number lifts the stack */
{
	int a = (int)(i & 255), b = (int)(i >> 8 & 255);
	if (a >= J_HEX && a <= J_BIN) return true;
	if (a == J_RS) return true;
	if (a == J_CHS) return J.flt && !X;
	if (a == J_F) return b == J_XY || b == J_ENT || (b >= 1 && b <= 3) || (b >= J_HEX && b <= J_BIN) || (b == J_RCL && J.flt);
	return a == J_G && (b == J_STO || b == J_RCL || b == J_XY);
}
static bool holds(ins i)                                /* leaves the display scrolled */
{
	int a = (int)(i & 255), b = (int)(i >> 8 & 255);
	return a == J_STO || (a == J_F && (b == J_ENT || b == J_XY)) || (a == J_G && (b == J_STO || b == J_RCL || (b >= 4 && b <= 6) || b == J_HEX || b == J_DEC));
}
static int perform(ins i)
{
	int e, a = (int)(i & 255), b = (int)(i >> 8 & 255); bool was = J.nolift; struct entry16 *n = &J.in;
	if (!enabled(i)) return IDLE;
	if (digit_of(a) >= 0) { e = type_digit(a); if (e == OK) J.off = 0; return e; }
	if (J.flt && a == J_DOT) {
		if (!n->on) begin();
		if (!n->eex && !n->point) { n->point = true; if (!n->n) { n->n = 1; n->d[0] = '0'; } }
		return OK;
	}
	if (a == J_F && b == J_CHS) {                   /* EEX */
		if (!n->on) begin();
		if (!n->eex && n->n - n->after <= 7) { if (!entered().s) { n->n = 1; n->d[0] = '1'; n->after = 0; n->point = false; } n->eex = true; X = from_num(entered()); }
		return OK;
	}
	if (J.flt && a == J_CHS && n->on) {
		if (n->eex) n->eneg = !n->eneg; else if (entered().s) n->neg = !n->neg;
		X = from_num(entered());
		return OK;
	}
	n->on = false;
	if (!still(i)) J.nolift = false;
	{ bool l = J.nolift; J.nolift = was; e = exec(i); J.nolift = l; }
	if (e != OK) { J.nolift = was; return e; }
	if (!holds(i)) J.off = 0;
	if (i == KEY1(J_ENT) || i == KEY2(J_G, J_BSP)) J.nolift = true;
	return OK;
}
static void failed(int e) { J.err = (int16_t)e; J.run = false; J.in.on = false; }
int calc16_step(void)
{
	int e, at; ins i;
	if (!J.run) return STEP_STOP;
	if (J.pc < 1 || J.pc > J.lines) {               /* past the last line: like RTN */
		J.in.on = J.nolift = false;
		if (!J.nret) { J.run = false; J.pc = 0; return STEP_STOP; }
		back();
	}
	at = J.pc;
	i = J.prog[at];
	J.pc = at < J.lines ? (int16_t)(at + 1) : 0;
	e = perform(i);
	if (e >= 0) { J.pc = (int16_t)at; failed(e); return STEP_STOP; }
	if (J.stopping && !J.in.on) J.run = false;
	if (!J.run) { J.stopping = false; return STEP_STOP; }
	return i == KEY2(J_G, J_XY) ? STEP_PAUSE : STEP_MORE;
}
void calc16_stop(void) { if (!J.in.on) J.run = false; else J.stopping = true; }
static void start(void)                                 /* line 0 stands for the end of the program: a pending return comes first */
{
	if (J.pc < 1) { if (J.nret) back(); else J.pc = J.lines ? 1 : 0; }
}
static void peek_line(void) { J.peek = PEEK_LINE; calc16_line(J.peeked, J.pc); }

/* ---- program mode ---- */
static int insert(ins i)
{
	if (J.lines == LINES16) return PRESS_FULL;
	memmove(&J.prog[J.pc + 2], &J.prog[J.pc + 1], (size_t)(J.lines - J.pc) * sizeof(ins));
	J.prog[++J.pc] = i;
	J.lines++;
	memset(J.nib + room(), 0, (size_t)(NIBBLES - room()));
	fresh();
	return PRESS_OK;
}
void calc16_program(const ins *p, int lines)
{
	memcpy(&J.prog[1], p, (size_t)lines * sizeof(ins));
	J.lines = (int16_t)lines; J.pc = 0;
	J.in.on = false;
	memset(J.nib + room(), 0, (size_t)(NIBBLES - room()));
	fresh();
}
static void delete(void)
{
	fresh();
	if (J.pc < 1) return;
	memmove(&J.prog[J.pc], &J.prog[J.pc + 1], (size_t)(J.lines - J.pc) * sizeof(ins));
	J.lines--; J.pc--;
}

/* ---- the keyboard ---- */
void calc16_cancel(void) { J.shift = J.pend = J.pend2 = 0; J.dot = false; }
static int complete(ins i)
{
	int e;
	calc16_cancel();
	if (J.prgm) return insert(i);
	e = perform(i);
	if (e >= 0) { failed(e); if (!holds(i)) J.off = 0; }
	return e == IDLE ? PRESS_BAD : PRESS_OK;
}
static char *add(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }
static char *number(char *o, int n, int least) { char t[12]; int l = 0; do { t[l++] = (char)('0' + n % 10); n /= 10; } while (n || l < least); while (l) *o++ = t[--l]; *o = 0; return o; }
static int shifted_f(int key)
{
	char *o = J.peeked; int i, b;
	switch (key) {
	case 0:                                         /* MEM */
		J.peek = PEEK_SHOW; if (!J.prgm) J.in.on = false;
		o = add(o, " P-"); o = number(o, (7 - J.lines % 7) % 7, 1); o = add(o, "  r-"); number(o, calc16_registers(), 3);
		return PRESS_OK;
	case J_DOT:                                     /* STATUS */
		J.peek = PEEK_SHOW; if (!J.prgm) J.in.on = false;
		o = add(o, "  "); o = number(o, J.sign, 1); *o++ = '-'; o = number(o, J.ws, 2); *o++ = '-';
		for (i = 3; i >= 0; i--) *o++ = (char)('0' + J.flag[i]);
		*o = 0;
		return PRESS_OK;
	case J_RDN: if (J.prgm) { J.lines = 0; J.pc = 0; fresh(); } else { J.in.on = J.nolift = false; J.pc = 0; fresh(); } return PRESS_OK;
	case J_BSP:                                     /* CLEAR PREFIX, and the mantissa */
		if (J.prgm || !J.flt) return PRESS_OK;
		J.in.on = false; J.peek = PEEK_SHOW;
		{ uint64_t m = X >> 12 & ones(40); *o++ = ' '; for (i = 9; i >= 0; i--) *o++ = (char)('0' + (m >> (4 * i) & 15)); *o = 0; }
		return PRESS_OK;
	case J_ENT: case J_RCL: J.pend = J_F; J.pend2 = (uint8_t)key; return PRESS_OK;
	case J_SST: case J_RS: return complete(KEY2(J_RCL, key));               /* f I and f (i) are short for RCL I and RCL (i) */
	case J_HEX: case J_DEC: case J_OCT: case J_BIN:
		if (!J.prgm && !J.flt) {
			b = J.base; J.in.on = false;
			J.base = key == J_HEX ? 16 : key == J_DEC ? 10 : key == J_OCT ? 8 : 2;
			if (J.base != b) J.off = 0;
			calc16_display(J.peeked); J.peek = PEEK_SHOW;
			J.base = (uint8_t)b;
			return PRESS_OK;
		}
	}
	return complete(KEY2(J_F, key));
}
static int shifted_g(int key)
{
	switch (key) {
	case J_RS: J.prgm = !J.prgm; J.in.on = false; J.off = 0; return PRESS_OK;
	case J_SST:                                     /* BST */
		J.in.on = false;
		J.pc = J.pc > 0 ? J.pc - 1 : J.lines;
		if (!J.prgm) peek_line();
		return PRESS_OK;
	case J_GTO: case 4: case 5: case 6: J.pend = J_G; J.pend2 = (uint8_t)key; return PRESS_OK;
	}
	return complete(KEY2(J_G, key));
}
static int plain(int key)
{
	switch (key) {
	case J_ON: return PRESS_ON;
	case J_STO: case J_RCL: case J_GSB: case J_GTO: J.pend = (uint8_t)key; return PRESS_OK;
	case J_BSP: if (J.prgm) delete(); else { backspace(); J.off = 0; } return PRESS_OK;
	case J_SST:
		if (J.prgm) { J.pc = J.pc < J.lines ? J.pc + 1 : 0; return PRESS_OK; }
		if (J.pc < 1) J.in.on = false;                  /* the end of the program ends a number, but only now */
		start();
		peek_line();
		if (!J.lines) { J.nolift = false; return PRESS_OK; }
		J.run = true;
		calc16_step();
		J.run = J.stopping = false;
		return PRESS_OK;
	case J_RS:
		if (J.prgm) break;
		J.in.on = false;
		start();
		peek_line();
		if (J.lines) J.run = true; else J.nolift = false;
		return PRESS_OK;
	}
	return complete(KEY1(key));
}
/* a key while an instruction waits for its second half. IDLE: it doesn't belong there, so the instruction is dropped and the key acts */
static int second(int key)
{
	int a = J.pend, b = J.pend2, d = digit_of(key);
	if (key == J_BSP && !J.prgm) { calc16_cancel(); clear_x(); J.off = 0; return PRESS_OK; }
	if (a == J_GTO && J.dot) {                      /* GTO . nnn */
		if (d < 0) return IDLE;
		if (d > 9) { calc16_cancel(); failed(1); return PRESS_OK; }
		J.line = (int16_t)(J.line * 10 + d);
		if (++J.lined < 3) return PRESS_OK;
		calc16_cancel(); J.in.on = false;
		if (J.line > J.lines) failed(4); else { J.pc = J.line; fresh(); }
		return PRESS_OK;
	}
	if (a == J_STO || a == J_RCL) {
		if (J.dot) return d < 0 ? IDLE : complete(KEY2(a, 50 + d));
		if (key == J_DOT) { J.dot = true; return PRESS_OK; }
		return d >= 0 || key == J_SST || key == J_RS ? complete(KEY2(a, key)) : IDLE;
	}
	if (a == J_GSB || a == J_GTO) {
		if (a == J_GTO && key == J_DOT) { J.dot = true; J.line = J.lined = 0; return PRESS_OK; }
		if (d < 0 && key != J_SST) return IDLE;
		if (a == J_GSB && !J.prgm) {
			int r = complete(KEY2(a, key));
			if (J.run) peek_line();
			return r;
		}
		return complete(KEY2(a, key));
	}
	if (a == J_G && b == J_GTO) return d < 0 ? IDLE : complete(KEY3(a, b, key));
	if (a == J_F && b == J_RCL && key == J_DOT) return complete(KEY3(a, b, key));
	if (d < 0) return IDLE;
	if (d > (a == J_G ? 5 : b == J_ENT ? 7 : 9)) { calc16_cancel(); failed(1); return PRESS_OK; }
	return complete(KEY3(a, b, key));
}
int calc16_press(int key)
{
	int r, f = J.shift;
	J.peek = PEEK_NONE;
	if (J.err != OK) { J.err = OK; calc16_cancel(); return PRESS_OK; }
	if (key == J_F || key == J_G) {
#ifndef FIRMWARE_TEST
		if (f == key) { J.shift = 0; return PRESS_OK; }         /* pressed by mistake: the original keeps the f */
#endif
		if (key == J_G || f == J_F) J.pend = 0;
		J.shift = (uint8_t)key;
		return PRESS_OK;
	}
	J.shift = 0;
	if (J.pend) {
		if (!f) r = second(key);
		else if (f == J_F && (key == J_SST || key == J_RS) && !J.dot && (J.pend == J_STO || J.pend == J_RCL || (key == J_SST && (J.pend == J_GSB || J.pend == J_GTO)))) r = second(key);
		else r = IDLE;
		if (r != IDLE) return r;
		calc16_cancel();
	}
	return f == J_F ? shifted_f(key) : f == J_G ? shifted_g(key) : plain(key);
}

/* ---- which key sequences are instructions: for program files ---- */
int calc16_seq(const uint8_t *k, int n)
{
	int a = k[0], b = n > 1 ? k[1] : 255, c = n > 2 ? k[2] : 255, d = n > 1 ? digit_of(k[n - 1]) : -1;
	bool dotted = n > 1 && k[n - 1] >= 50 && k[n - 1] <= 65;
	if (n == 1) {
		if (a == J_F || a == J_G || a == J_STO || a == J_RCL || a == J_GSB || a == J_GTO) return SEQ_MORE;
		return digit_of(a) >= 0 || a == J_DIV || a == J_MUL || (a >= J_HEX && a <= J_RS && a != 27 && a != 28 && a != 29) || a == J_RDN || a == J_XY || a == J_ENT || a == J_ADD || a == J_DOT || a == J_CHS ? SEQ_KEY : SEQ_BAD;
	}
	if (n == 2) {
		if (a == J_STO || a == J_RCL) return d >= 0 || dotted || b == J_SST || b == J_RS ? SEQ_KEY : b == J_DOT ? SEQ_MORE : SEQ_BAD;
		if (a == J_GSB || a == J_GTO) return d >= 0 || b == J_SST ? SEQ_KEY : SEQ_BAD;
		if (a == J_F) return b == J_ENT || b == J_RCL ? SEQ_MORE : b == 0 || b == J_DOT || b == J_RDN || b == J_BSP || b == J_ON || b == J_F || b == J_G ? SEQ_BAD : SEQ_KEY;
		if (a == J_G) return b == J_GTO || (b >= 4 && b <= 6) ? SEQ_MORE : b == J_RS || b == J_SST || b == J_ON || b == J_F || b == J_G ? SEQ_BAD : SEQ_KEY;
		return SEQ_BAD;
	}
	if (a == J_F && b == J_ENT) return d >= 0 && d < 8 ? SEQ_KEY : SEQ_BAD;
	if (a == J_F && b == J_RCL) return c == J_DOT || (d >= 0 && d < 10) ? SEQ_KEY : SEQ_BAD;
	if (a == J_G && b == J_GTO) return d >= 0 ? SEQ_KEY : SEQ_BAD;
	return a == J_G && b >= 4 && b <= 6 && d >= 0 && d < 6 ? SEQ_KEY : SEQ_BAD;
}

/* ---- the display ---- */
static char *put_number(char *o, uint64_t v, int base)  /* without a sign */
{
	char t[66]; int l = 0;
	do { t[l++] = "0123456789ABCDEF"[v % (unsigned)base]; v /= (unsigned)base; } while (v);
	while (l) *o++ = t[--l];
	*o = 0;
	return o;
}
static void put_float(char *o, num a);
void calc16_number(char *o, uint64_t v, int base)
{
	if (J.flt) { put_float(o, to_num(v)); return; }
	if (base == 10 && minus(v)) { *o++ = '-'; v = size(v); }
	put_number(o, v, base);
}
static char *code(char *o, int k)
{
	if (k >= 50) { *o++ = '.'; k = k < 60 ? k - 50 : k - 60 + 11; }
	if (k >= 11 && k <= 16) *o++ = (char)("AbCdEF"[k - 11]); else o = number(o, k, 1);
	*o = 0;
	return o;
}
void calc16_line(char *o, int line)
{
	ins i = J.prog[line]; int a = (int)(i & 255), b = (int)(i >> 8 & 255), c = (int)(i >> 16 & 255), l; char t[16], *p = t;
	*o++ = ' '; o = number(o, line, 3); *o++ = '-';
	if (!line) { add(o, J.nret ? "     F" : "      "); return; }
	p = code(p, a);
	if (c != 255) {
		*p++ = ','; if (b < 10) *p++ = ' '; p = code(p, b); *p++ = ',';
		if (c < 10 || (c >= 11 && c <= 16)) *p++ = ' ';
		code(p, c);
	} else if (b != 255) { *p++ = ' '; code(p, b); }
	for (l = 0, p = t; *p; p++) l += *p != '.' && *p != ',';
	while (l++ < 6) *o++ = ' ';
	add(o, t);
}
static void put_float(char *o, num a)
{
	uint64_t m; char d[20]; int i, n = J.digits, e; num r;
	if (a.s < 0) *o++ = '-'; else *o++ = ' ';
	if (n != SCI16 && (!a.s || a.e < 10)) {
		int w = a.s && a.e > 0 ? a.e + 1 : 1;           /* digits before the point */
		r = a;
		if (a.s) for (; ; n++) {                        /* a small number gets as many places as it takes to show something */
			if (w + n > 10) n = 10 - w;
			i = a.e + 1 + n;                        /* digits that remain */
			r = i > 0 ? n_digits(a, i) : i == 0 && a.m >= 500000000000000000ull ? n_make(a.s, 1, -n) : N0;
			if (r.s || w + n == 10) break;
		}
		if (!a.s || (r.s && r.e < 10)) {
			if (r.s && r.e > 0) w = r.e + 1;
			if (w + n > 10) n = 10 - w;
			for (m = r.m, i = 0; i < 18; i++) { d[17 - i] = (char)('0' + m % 10); m /= 10; }
			for (i = 0; i < w; i++) { *o++ = r.s && r.e >= 0 ? d[i] : '0'; if (i < w - 1 && (w - 1 - i) % 3 == 0) *o++ = ','; }
			*o++ = '.';
			for (i = 0; i < n; i++) { int at = (r.s ? r.e : 0) + 1 + i; *o++ = r.s && at >= 0 ? d[at] : '0'; }
			*o = 0;
			return;
		}
	}
	for (m = a.m, i = 0; i < 18; i++) { d[17 - i] = (char)('0' + m % 10); m /= 10; }
	*o++ = d[0]; *o++ = '.';
	for (i = 1; i < 7; i++) *o++ = d[i];
	e = a.s ? a.e : 0;
	*o++ = e < 0 ? '-' : ' ';
	number(o, e < 0 ? -e : e, 2);
}
static void fill_out(char *o)                           /* spaces up to the 11th place */
{
	int n = 0; char *p;
	for (p = o; *p; p++) n += *p != '.' && *p != ',';
	while (n++ < 11) *p++ = ' ';
	*p = 0;
}
void calc16_display(char *o)
{
	struct entry16 *e = &J.in; char t[70], *p = o; int i, w, n, full, bits, more = 0;
	if (J.err != OK) { p = add(o, "  Error "); *p++ = (char)('0' + J.err); *p = 0; fill_out(o); return; }
	if (J.prgm) { calc16_line(o, J.pc); return; }
	if (J.flt) {
		if (!e->on) { put_float(o, to_num(X)); fill_out(o); return; }
		*p++ = e->neg ? '-' : ' ';
		w = e->n - e->after; n = e->eex ? 7 : 10;
		for (i = 0; i < e->n && i < n; i++) {
			*p++ = e->d[i];
			if (i == w - 1 && e->point) *p++ = '.';
			else if (i < w - 1 && (w - 1 - i) % 3 == 0) *p++ = ',';
		}
		*p = 0;
		if (e->eex) { for (; i < 7; i++) *p++ = ' '; *p++ = e->eneg ? '-' : ' '; number(p, e->e, 2); }
		fill_out(o);
		return;
	}
	bits = J.base == 16 ? 4 : J.base == 8 ? 3 : 1;
	full = (J.ws + bits - 1) / bits;
	p = put_number(t, J.base == 10 ? size(X) : X, J.base);
	n = (int)(p - t);
	w = e->on ? e->n : 1;
	if (J.flag[3] && J.base != 10) w = full, more = full;
	if (n > more) more = n;
	if (n < w) { memmove(t + w - n, t, (size_t)n + 1); memset(t, '0', (size_t)(w - n)); n = w; }
	memset(o, ' ', 9);
	for (i = 0; i < 8; i++) { int at = n - 1 - J.off - i; if (at >= 0) o[8 - i] = t[at] == 'B' ? 'b' : t[at] == 'D' ? 'd' : t[at]; }
	if (J.base == 10 && minus(X)) { for (i = 8; i > 0 && o[i] != ' '; i--) ; o[i] = '-'; }
	p = o + 9; *p++ = ' ';
	if (more - J.off > 8) *p++ = '.';
	*p++ = J.base == 16 ? 'h' : J.base == 10 ? 'd' : J.base == 8 ? 'o' : 'b';
	if (J.off) *p++ = '.';
	*p = 0;
}
