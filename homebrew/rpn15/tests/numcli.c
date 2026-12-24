/* numcli.c - num.c on the PC for numtest.py. Reads lines "function a b", numbers as digits e exponent; writes the answers in the same way */
#include "../core/num.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static num read_num(const char *s)
{
	int sign = 1; uint64_t m = 0;
	if (*s == '-') { sign = -1; s++; }
	while (*s >= '0' && *s <= '9') m = m * 10 + (unsigned)(*s++ - '0');
	return n_make(sign, m, *s == 'e' ? atoi(s + 1) : 0);
}
static void put(num a) { a = n_round(a); printf("%s%llue%d ", a.s < 0 ? "-" : "", (unsigned long long)a.m / 100000000, a.s ? a.e - 9 : 0); }
int main(void)
{
	static const struct { const char *name; num (*f)(num); } one[] = { { "sqrt", n_sqrt }, { "ln", n_ln }, { "exp", n_exp }, { "p10", n_pow10 }, { "atan", n_atan },
		{ "asin", n_asin }, { "acos", n_acos }, { "sinh", n_sinh }, { "cosh", n_cosh }, { "tanh", n_tanh }, { "asinh", n_asinh }, { "acosh", n_acosh }, { "atanh", n_atanh }, { "fact", n_fact } };
	static const struct { const char *name; num (*f)(num, num); } two[] = { { "add", n_add }, { "sub", n_sub }, { "mul", n_mul }, { "div", n_div } };
	char f[20], a[60], b[60]; unsigned i;
	while (scanf("%19s %59s %59s", f, a, b) == 3) {
		num x = read_num(a), y = read_num(b), s, c;
		for (i = 0; i < sizeof one / sizeof *one; i++) if (!strcmp(f, one[i].name)) put(one[i].f(x));
		for (i = 0; i < sizeof two / sizeof *two; i++) if (!strcmp(f, two[i].name)) put(two[i].f(x, y));
		if (!strcmp(f, "pow")) put(n_exp(n_mul(y, n_ln(x))));
		if (!strcmp(f, "sd") || !strcmp(f, "sr") || !strcmp(f, "sg")) { n_sincos(x, f[1] == 'd' ? DEG : f[1] == 'r' ? RAD : GRD, &s, &c); put(s); put(c); }
		puts("");
	}
	return 0;
}
