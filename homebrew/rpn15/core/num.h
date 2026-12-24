/* num.h - decimal numbers for the calculator. No binary floating point anywhere: 0.1 is 0.1, as on the 15C.
 *
 * A number is s * m / 10^17 * 10^e, with m from 10^17 up to 10^18 - 1: 18 digits. What the user sees, the stack and the registers have
 * 10 digits (n_round), as the 15C has. The other 8 are for the steps inside a function, so that its answer is the
 * exact one rounded to 10 digits. */
#ifndef NUM_H
#define NUM_H
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint64_t m; int16_t e; int8_t s; uint8_t mat; } num;      /* s: -1, 0, 1. mat: 0, or 1-5 for "matrix A-E" */
typedef struct { num re, im; } cnum;

extern bool n_over;                     /* set when a result was too large: n_round then gives 9.999999999e99 */
extern const num N0, N1, N2, N10, NPI;

num n_round(num a);                     /* to 10 digits; below 1e-99 becomes 0 */
num n_digits(num a, int n);             /* to n digits (1-18), half away from zero */
num n_int(int v);
num n_make(int s, uint64_t digits, int exp10);          /* s * digits * 10^exp10 */
int n_toint(num a);                     /* the integer part, limited to +-999999999 */

num n_add(num a, num b), n_sub(num a, num b), n_mul(num a, num b), n_div(num a, num b);         /* n_div: b is not 0 */
num n_divi(num a, uint32_t d);
num n_neg(num a), n_abs(num a), n_half(num a), n_trunc(num a), n_frac(num a), n_mod(num a, num b);       /* n_mod: a and b >= 0; exact */
int n_cmp(num a, num b);                /* -1, 0, 1 */
num n_sqrt(num a), n_ln(num a), n_ln1p(num a), n_exp(num a), n_expm1(num a), n_pow10(num a);
num n_atan(num a), n_atan2(num y, num x), n_hypot(num a, num b);
num n_asin(num a), n_acos(num a);       /* radians */
enum { DEG, RAD, GRD };
void n_sincos(num a, int unit, num *s, num *c);
num n_from_rad(num a, int unit), n_to_rad(num a, int unit);
num n_sinh(num a), n_cosh(num a), n_tanh(num a), n_asinh(num a), n_acosh(num a), n_atanh(num a);
num n_fact(num a);                      /* x!, and gamma(x+1) between the integers */

cnum c_mul(cnum a, cnum b), c_div(cnum a, cnum b), c_sqrt(cnum a), c_ln(cnum a), c_exp(cnum a);
#endif
