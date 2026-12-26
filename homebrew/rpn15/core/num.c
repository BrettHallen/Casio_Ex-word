/* num.c - see num.h */
#include "num.h"

#define P9  1000000000u
#define P17 100000000000000000ull
#define P18 1000000000000000000ull
#define C(m, e) { m##ull, e, 1, 0 }

bool n_over;
const num N0 = { 0, 0, 0, 0 }, N1 = C(100000000000000000, 0), N2 = C(200000000000000000, 0), N10 = C(100000000000000000, 1);
const num NPI = C(314159265358979324, 0);
static const num HALFPI = C(157079632679489662, 0), QUARTPI = C(785398163397448310, -1), LN10 = C(230258509299404568, 0);
static const num RT2_1 = C(414213562373095049, -1), LN2PI2 = C(918938533204672742, -1);         /* sqrt(2) - 1; ln(2 pi) / 2 */
static const num NMAX = C(999999999900000000, 99);

static const uint64_t p10[19] = { 1ull, 10ull, 100ull, 1000ull, 10000ull, 100000ull, 1000000ull, 10000000ull, 100000000ull, 1000000000ull,
	10000000000ull, 100000000000ull, 1000000000000ull, 10000000000000ull, 100000000000000ull, 1000000000000000ull, 10000000000000000ull, P17, P18 };

/* ---- basics ---- */
/* m has a remainder below it that is not 0. Rounding later only needs to know whether it is just below, on or just above a half, so
 * a last digit 0 or 5 is made one larger. That keeps every sum, product, quotient and root correctly rounded at 10 digits. */
static uint64_t sticky(uint64_t m, bool rest) { return rest && m % 5 == 0 ? m + 1 : m; }

static num norm(int s, uint64_t m, int e)
{
	num r = { m, 0, (int8_t)s, 0 };
	if (!m || !s) return N0;
	while (r.m >= P18) { r.m = sticky(r.m / 10, r.m % 10 != 0); e++; }
	while (r.m < P9) { r.m *= P9; e -= 9; }
	while (r.m < P17) { r.m *= 10; e--; }
	if (e < -20000) return N0;                      /* far outside anything n_round keeps */
	if (e > 20000) e = 20000;
	r.e = (int16_t)e;
	return r;
}
num n_make(int s, uint64_t digits, int exp10) { return norm(s, digits, exp10 + 17); }
num n_int(int v) { return n_make(v < 0 ? -1 : v > 0, v < 0 ? 0u - (unsigned)v : (unsigned)v, 0); }
num n_digits(num a, int n)
{
	uint64_t u;
	if (!a.s || n >= 18) return a;
	if (n < 0) return N0;
	u = p10[18 - n];
	return norm(a.s, (a.m + u / 2) / u * u, a.e);          /* n = 0: 10^18 or 0 */
}
num n_round(num a)
{
	if (a.mat) return a;
	a = n_digits(a, 10);
	if (a.s && a.e < -99) return N0;
	if (a.s && a.e > 99) { int s = a.s; a = NMAX; a.s = (int8_t)s; n_over = true; }
	return a;
}
num n_neg(num a) { a.s = (int8_t)-a.s; return a; }
num n_abs(num a) { if (a.s < 0) a.s = 1; return a; }

static int cmpabs(num a, num b)
{
	if (!a.s || !b.s) return (a.s != 0) - (b.s != 0);
	if (a.e != b.e) return a.e < b.e ? -1 : 1;
	return a.m == b.m ? 0 : a.m < b.m ? -1 : 1;
}
int n_cmp(num a, num b)
{
	if (a.s != b.s) return a.s < b.s ? -1 : 1;
	return a.s < 0 ? cmpabs(b, a) : cmpabs(a, b);
}
num n_add(num a, num b)
{
	int d; uint64_t x, y, rest;
	if (!a.s) return b;
	if (!b.s) return a;
	if (cmpabs(a, b) < 0) { num t = a; a = b; b = t; }
	d = a.e - b.e;
	/* one digit more than 18, so that a difference that loses its first digit still has 18 good ones */
	if (a.s == b.s) {
		if (d >= 19) { a.m = sticky(a.m, true); return a; }
		x = a.m; y = b.m / p10[d > 18 ? 18 : d]; rest = b.m % p10[d > 18 ? 18 : d];
		return norm(a.s, sticky(x + y, rest != 0), a.e);
	}
	if (d >= 20) return a;                          /* below what 18 digits can show */
	x = a.m * 10;
	if (d == 0) return norm(a.s, a.m - b.m, a.e);
	y = d - 1 > 18 ? 0 : b.m / p10[d - 1]; rest = d - 1 > 18 ? b.m : b.m % p10[d - 1];
	if (rest) y++;                                  /* the true difference is a bit larger than x - y */
	return norm(a.s, sticky(x - y, rest != 0), a.e - 1);
}
num n_sub(num a, num b) { return n_add(a, n_neg(b)); }
num n_mul(num a, num b)
{
	uint32_t a1, a0, b1, b0; uint64_t hi, mid, lo; int e = a.e + b.e + 1;
	if (!a.s || !b.s) return N0;
	a1 = (uint32_t)(a.m / P9); a0 = (uint32_t)(a.m - (uint64_t)a1 * P9);
	b1 = (uint32_t)(b.m / P9); b0 = (uint32_t)(b.m - (uint64_t)b1 * P9);
	mid = (uint64_t)a1 * b0 + (uint64_t)a0 * b1;
	hi = mid / P9;
	lo = (mid - hi * P9) * P9 + (uint64_t)a0 * b0;
	hi += (uint64_t)a1 * b1;
	if (lo >= P18) { lo -= P18; hi++; }
	if (hi < P17) { uint32_t d = (uint32_t)(lo / P17); hi = hi * 10 + d; lo -= d * P17; e--; }
	return norm(a.s * b.s, sticky(hi, lo != 0), e);
}
num n_div(num a, num b)
{
	uint64_t r = a.m, q = 0; int i, e = a.e - b.e;
	if (!a.s) return N0;
	if (!b.s) { b = n_make(1, 1, 9999); b.s = a.s; return b; }        /* callers check for this; it must only not hang */
	if (r < b.m) { r *= 10; e--; }
	for (i = 0; i < 18; i++) {
		int d = 0;
		if (r >= b.m * 4) { r -= b.m * 4; d = 4; if (r >= b.m * 4) { r -= b.m * 4; d = 8; } }
		while (r >= b.m) { r -= b.m; d++; }
		q = q * 10 + (unsigned)d;
		r *= 10;
	}
	return norm(a.s * b.s, sticky(q, r != 0), e);
}
num n_divi(num a, uint32_t d)
{
	uint64_t q, r; int k = 0;
	if (!a.s) return a;
	q = a.m / d; r = a.m % d;
	while (q < P17) { r *= 10; q = q * 10 + r / d; r %= d; k++; }
	return norm(a.s, sticky(q, r != 0), a.e - k);
}
num n_half(num a) { return n_divi(a, 2); }
num n_trunc(num a)
{
	if (!a.s || a.e < 0) return N0;
	if (a.e < 17) a.m -= a.m % p10[17 - a.e];
	return a;
}
num n_frac(num a) { return a.s && a.e < 0 ? a : n_sub(a, n_trunc(a)); }
int n_toint(num a)
{
	int v;
	if (!a.s || a.e < 0) return 0;
	v = a.e > 8 ? 999999999 : (int)(a.m / p10[17 - a.e]);
	return a.s < 0 ? -v : v;
}
num n_mod(num a, num b)
{
	uint64_t r = a.m; int e = a.e;
	if (cmpabs(a, b) < 0) return a;
	for (;; e--) {
		while (r >= b.m) r -= b.m;
		if (e == b.e || !r) break;
		r *= 10;
	}
	return norm(1, r, b.e);
}
num n_sqrt(num a)
{
	uint64_t v, r = 0, bit = 1ull << 62; num x;
	if (a.s <= 0) return N0;
	/* 9 digits with whole numbers, then one step of Newton's method makes 18 of them */
	v = a.e & 1 ? a.m : a.m / 10;
	while (bit > v) bit >>= 2;
	for (; bit; bit >>= 2) if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1;
	x = norm(1, r, 17 - 8 + (a.e >> 1));
	x = n_half(n_add(x, n_div(a, x)));
	/* so close to the middle of two 10-digit numbers that the last digits can't be trusted: the 11 digits of the middle, squared, decide */
	if (x.m % 100000000 - 49999990 <= 20) {
		uint64_t t = x.m / 100000000 * 10 + 5;
		num hi = n_make(1, t / 100000, x.e - 5), lo = n_make(1, t % 100000, x.e - 10);
		num rest = n_sub(n_sub(n_sub(a, n_mul(hi, hi)), n_mul(n_add(hi, hi), lo)), n_mul(lo, lo));        /* a - t^2: all of it is exact */
		x.m = t * 10000000 + (uint64_t)(int64_t)rest.s;
	}
	return x;
}

/* ---- exponentials and logarithms ---- */
static bool tiny(num term, num sum) { return !term.s || term.e < sum.e - 18; }
/* x + x^3/3 + x^5/5 ..., or with alternating signs */
static num atan_series(num x, bool alternate)
{
	num sq = n_mul(x, x), p = x, sum = x, t; uint32_t k;
	if (alternate) sq = n_neg(sq);
	for (k = 3; ; k += 2) {
		p = n_mul(p, sq);
		t = n_divi(p, k);
		if (tiny(t, sum)) return sum;
		sum = n_add(sum, t);
	}
}
static num ln1p_series(num a)                           /* for a from -0.5 to 1 */
{
	num y;
	if (!a.s) return N0;
	y = atan_series(n_div(a, n_add(N2, a)), false);
	return n_add(y, y);
}
num n_ln1p(num a) { return n_cmp(n_abs(a), n_make(1, 4, -1)) > 0 ? n_ln(n_add(N1, a)) : ln1p_series(a); }
num n_ln(num a)                                         /* a > 0 */
{
	static const num lnk[9] = { C(0, 0), C(693147180559945309, -1), C(109861228866810969, 0), C(138629436111989062, 0), C(160943791243410037, 0),
		C(179175946922805500, 0), C(194591014905531331, 0), C(207944154167983593, 0), C(219722457733621938, 0) };
	num x = a; int k;
	if (n_cmp(a, n_make(1, 6, -1)) > 0 && n_cmp(a, n_make(1, 14, -1)) < 0) return ln1p_series(n_sub(a, N1));
	x.e = 0;
	k = (int)(x.m / P17);
	x = ln1p_series(n_sub(n_divi(x, (uint32_t)k), N1));
	if (k > 1) x = n_add(x, lnk[k - 1]);
	return n_add(x, n_mul(n_int(a.e), LN10));
}
static num exp_series(num r)                            /* e^r - 1 */
{
	num t = r, sum = r; uint32_t k;
	if (!r.s) return N0;
	for (k = 2; ; k++) {
		t = n_divi(n_mul(t, r), k);
		if (tiny(t, sum)) return sum;
		sum = n_add(sum, t);
	}
}
static num scaled(num a, int e) { if (a.s) a.e = (int16_t)(a.e + e); return a; }
static num pow10_split(num r, int n)                    /* 10^n * e^r, |r| < 2.4 */
{
	num y = n_add(N1, exp_series(n_divi(r, 4)));
	y = n_mul(y, y);
	return scaled(n_mul(y, y), n);
}
num n_exp(num a)
{
	int n;
	if (n_cmp(n_abs(a), n_int(20000)) > 0) return a.s > 0 ? n_make(1, 1, 9999) : N0;
	n = n_toint(n_div(a, LN10));
	return pow10_split(n_sub(a, n_mul(n_int(n), LN10)), n);
}
num n_pow10(num a)
{
	if (n_cmp(n_abs(a), n_int(9999)) > 0) return a.s > 0 ? n_make(1, 1, 9999) : N0;
	return pow10_split(n_mul(n_frac(a), LN10), n_toint(a));
}
num n_expm1(num a) { return n_cmp(n_abs(a), N1) < 0 ? exp_series(a) : n_sub(n_exp(a), N1); }

/* ---- trigonometry ---- */
num n_atan(num a)
{
	num x = n_abs(a), base = N0; bool inv = false;
	if (n_cmp(x, N1) > 0) { x = n_div(N1, x); inv = true; }
	if (n_cmp(x, RT2_1) > 0) { x = n_div(n_sub(x, N1), n_add(x, N1)); base = QUARTPI; }
	if (x.s) x = atan_series(x, true);
	x = n_add(base, x);
	if (inv) x = n_sub(HALFPI, x);
	return a.s < 0 ? n_neg(x) : x;
}
num n_atan2(num y, num x)
{
	num r;
	if (!x.s) { r = y.s ? HALFPI : N0; if (y.s < 0) r.s = -1; return r; }
	r = n_atan(n_div(y, x));
	return x.s > 0 ? r : y.s < 0 ? n_sub(r, NPI) : n_add(r, NPI);
}
num n_hypot(num a, num b) { return !b.s ? n_abs(a) : !a.s ? n_abs(b) : n_sqrt(n_add(n_mul(a, a), n_mul(b, b))); }
num n_asin(num a) { return n_atan2(a, n_sqrt(n_mul(n_sub(N1, a), n_add(N1, a)))); }
num n_acos(num a)
{
	num x = n_atan2(n_sqrt(n_sub(N1, a)), n_sqrt(n_add(N1, a)));
	return n_add(x, x);
}
static num unit_quarter(int unit)                       /* for radians, the 13 digits of pi that the 15C reduces with, so sin(3.141592654) = -4.1e-10 */
{
	return unit == DEG ? n_int(90) : unit == GRD ? n_int(100) : n_make(1, 1570796326795ull, -12);
}
num n_to_rad(num a, int unit) { return unit == RAD ? a : n_divi(n_mul(a, NPI), unit == DEG ? 180 : 200); }
num n_from_rad(num a, int unit) { return unit == RAD ? a : n_div(n_mul(a, n_int(unit == DEG ? 180 : 200)), NPI); }
static num sin_series(num x, num first, uint32_t k)     /* first - first x^2 / ((k)(k+1)) + ... */
{
	num sq = n_neg(n_mul(x, x)), t = first, sum = first;
	if (!sq.s || !first.s) return first;
	for (;; k += 2) {
		t = n_divi(n_mul(t, sq), k * (k + 1));
		if (tiny(t, sum)) return sum;
		sum = n_add(sum, t);
	}
}
void n_sincos(num a, int unit, num *s, num *c)
{
	num q = unit_quarter(unit), x = n_mod(n_abs(a), n_mul(n_int(4), q)), t; int n = 0;
	while (n_cmp(x, q) >= 0) { x = n_sub(x, q); n++; }
	if (n_cmp(n_add(x, x), q) > 0) { x = n_sub(x, q); n++; }          /* now -45 to 45 degrees around a quarter */
	x = n_to_rad(x, unit);
	*s = sin_series(x, x, 2);
	*c = sin_series(x, N1, 1);
	if (n & 1) { t = *s; *s = *c; *c = n_neg(t); }
	if (n & 2) { *s = n_neg(*s); *c = n_neg(*c); }
	if (a.s < 0) *s = n_neg(*s);
}

/* ---- hyperbolic ---- */
num n_sinh(num a)
{
	num u;
	if (n_cmp(n_abs(a), n_int(300)) > 0) { u = n_make(1, 1, 999); u.s = a.s; return u; }
	u = n_expm1(n_abs(a));
	u = n_half(n_add(u, n_div(u, n_add(u, N1))));
	return a.s < 0 ? n_neg(u) : u;
}
num n_cosh(num a) { num u = n_exp(n_abs(a)); return n_half(n_add(u, n_div(N1, u))); }
num n_tanh(num a)
{
	num u;
	if (n_cmp(n_abs(a), n_int(30)) > 0) { u = N1; u.s = a.s; return u; }
	u = n_expm1(n_add(a, a));
	return n_div(u, n_add(u, N2));
}
num n_asinh(num a)
{
	num x = n_abs(a), q;
	if (!a.s) return N0;
	q = n_mul(x, x);
	x = n_ln1p(n_add(x, n_div(q, n_add(N1, n_sqrt(n_add(N1, q))))));
	return a.s < 0 ? n_neg(x) : x;
}
num n_acosh(num a) { num t = n_sub(a, N1); return n_ln1p(n_add(t, n_sqrt(n_mul(t, n_add(t, N2))))); }
num n_atanh(num a) { return n_half(n_ln1p(n_div(n_add(a, a), n_sub(N1, a)))); }

/* ---- x! ---- */
num n_fact(num a)
{
	/* Stirling's series for ln(z!) from z = 25 on; below, z! = (z+k)! / ((z+1)(z+2)...(z+k)) */
	static const struct { int8_t s; uint16_t n, d; } b[7] = { { 1, 1, 12 }, { -1, 1, 360 }, { 1, 1, 1260 }, { -1, 1, 1680 }, { 1, 1, 1188 }, { -1, 691, 0 }, { 1, 1, 156 } };
	num p = N1, z = a, sum, q, t; int i, n;
	if (!n_frac(a).s && a.s < 0) { n_over = true; t = NMAX; t.s = -1; return t; }
	if (!n_frac(a).s && a.e < 2) {
		for (i = 2, n = n_toint(a); i <= n; i++) p = n_mul(p, n_int(i));
		return p;
	}
	if (n_cmp(a, n_int(100)) > 0) return n_make(1, 1, 999);
	if (n_cmp(a, n_int(-120)) < 0) return N0;
	while (n_cmp(z, n_int(25)) < 0) { z = n_add(z, N1); p = n_mul(p, z); }
	sum = n_add(n_sub(n_mul(n_add(z, n_make(1, 5, -1)), n_ln(z)), z), LN2PI2);
	t = n_div(N1, z); q = n_mul(t, t);
	for (i = 0; i < 7; i++, t = n_mul(t, q)) {
		num k = n_mul(t, n_int(b[i].s * b[i].n));
		sum = n_add(sum, b[i].d ? n_divi(k, b[i].d) : n_divi(k, 360360));
	}
	return n_div(n_exp(sum), p);
}

/* ---- complex ---- */
cnum c_mul(cnum a, cnum b)
{
	cnum r = { n_sub(n_mul(a.re, b.re), n_mul(a.im, b.im)), n_add(n_mul(a.re, b.im), n_mul(a.im, b.re)) };
	return r;
}
cnum c_div(cnum a, cnum b)
{
	num d = n_add(n_mul(b.re, b.re), n_mul(b.im, b.im)); cnum r;
	b.im = n_neg(b.im);
	r = c_mul(a, b);
	r.re = n_div(r.re, d); r.im = n_div(r.im, d);
	return r;
}
cnum c_sqrt(cnum a)
{
	cnum r; num h;
	if (!a.im.s) { r.re = a.re.s >= 0 ? n_sqrt(a.re) : N0; r.im = a.re.s < 0 ? n_sqrt(n_neg(a.re)) : N0; return r; }
	h = n_sqrt(n_half(n_add(n_abs(a.re), n_hypot(a.re, a.im))));
	r.re = h; r.im = n_div(a.im, n_add(h, h));
	if (a.re.s < 0) { r.im = a.im.s < 0 ? n_neg(h) : h; r.re = n_div(n_abs(a.im), n_add(h, h)); }
	return r;
}
cnum c_ln(cnum a)
{
	cnum r = { n_ln(n_hypot(a.re, a.im)), n_atan2(a.im, a.re) };
	return r;
}
cnum c_exp(cnum a)
{
	num m = n_exp(a.re); cnum r;
	n_sincos(a.im, RAD, &r.im, &r.re);
	r.re = n_mul(m, r.re); r.im = n_mul(m, r.im);
	return r;
}
