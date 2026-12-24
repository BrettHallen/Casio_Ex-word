/* calc.h - the calculator: stack, registers, matrices, program memory and every key. No screen, keyboard or files in here.
 *
 * An instruction is its key codes, as the 15C shows them in program mode: row and column of each key ("f LBL A" = 42 21 11), except
 * that the digit keys are 0-9 and .0-.9 are 50-59. KEY1/2/3 pack them into one number. */
#ifndef CALC_H
#define CALC_H
#include "num.h"

typedef uint32_t ins;
#define KEY1(a)     ((ins)0xffff00 | (a))
#define KEY2(a, b)  ((ins)0xff0000 | (b) << 8 | (a))
#define KEY3(a, b, c) ((ins)(c) << 16 | (b) << 8 | (a))
#define USER_BIT    0x1000000u                          /* entered in USER mode: STO A and the like move on to the next element */
enum { K_DIV = 10, K_SQRT, K_EXP, K_POW10, K_POW, K_INV, K_CHS, K_MUL = 20, K_SST, K_GTO, K_SIN, K_COS, K_TAN, K_EEX,
	K_SUB = 30, K_RS, K_GSB, K_RDN, K_XY, K_BSP, K_ENT, K_ADD = 40, K_ON, K_F, K_G, K_STO, K_RCL, K_DOT = 48, K_SIGMA };

#define MAXLINES 999
#define MAXREG   200            /* registers and matrix elements together. A real 15C has 64 to share with the program, the 2023 one up to 192 */
#define MAXRET   7
enum { FIX, SCI, ENG };

struct matrix { uint8_t rows, cols, lu; uint8_t piv[MAXREG]; };         /* lu: it holds an LU decomposition */
struct entry { bool on, point, eex, neg, eneg; uint8_t n, after, e; char d[24]; };  /* the number being typed */
struct solver { bool on, kbd, haspos, hasneg; uint8_t phase, bad, slow; int16_t line, back, count; num a, fa, b, fb, x, pos, neg, width; };
#define LEVELS 14
struct integ { bool on, kbd; uint8_t level; int16_t line, back; int32_t i; num a, b, sum, esum, row[LEVELS + 1], err, last, before; };

struct calc {
	num st[4], im[4];               /* X Y Z T and their imaginary parts */
	num lx, lxi, I, el[MAXREG];     /* LSTx; the index register; registers from the bottom, matrix elements from `dd` + 1 on */
	int16_t dd;                     /* the highest register, as in "19 DIM (i)" */
	struct matrix mat[6];           /* 1-5 = A-E */
	uint8_t result, unit, mode, digits;
	bool flag[10], user, nolift, imclear;   /* nolift: the next number replaces X */
	uint64_t seed;
	ins prog[MAXLINES + 1];         /* from 1 */
	int16_t lines, pc;              /* pc: the line that runs next, or 0 */
	int16_t ret[MAXRET + 1]; uint8_t nret;
	bool run;
	int16_t err;                    /* -1, or the number to show after "Error" */
	bool prgm; uint8_t seq[4]; int seqn; int16_t line, lined;    /* program mode; the keys of an unfinished instruction; "GTO CHS nnn" so far */
	struct entry in;
	struct solver so;
	struct integ in_;
};
extern struct calc C;

void calc_reset(void);
enum { SEQ_BAD, SEQ_MORE, SEQ_KEY, SEQ_DO };            /* SEQ_KEY: an instruction. SEQ_DO: complete, but never part of a program */
int calc_seq(const uint8_t *k, int n);
int calc_key(uint8_t *k, int *n, int key);              /* adds a key to the n so far; k has room for 4 */
ins calc_pack(const uint8_t *k, int n);
bool calc_user(ins i);
void calc_do(ins i);                                    /* a key from the keyboard, in run mode. May start the program (C.run) */
enum { STEP_MORE, STEP_STOP, STEP_PAUSE };
int calc_step(void);                                    /* runs one line */
void calc_stop(void);                                   /* the user stops the program; R/S goes on */
void calc_start(void);                                  /* R/S */
bool calc_insert(ins i);                                /* program mode: after line pc, which then moves on */
void calc_delete(void);                                 /* program mode: line pc */
bool calc_goto(int line);
void calc_backspace(void);
/* one key of the keyboard, by its code (f and g are keys as well), as the 15C treats it. The rest is for the screen to do */
enum { PRESS_OK, PRESS_BAD, PRESS_MEM, PRESS_IMAGINARY, PRESS_MANTISSA, PRESS_ON, PRESS_FULL };
int calc_press(int key);
void calc_number(char *to, num a);                      /* as the display shows it */
void calc_display(char *to);                            /* X, the number being typed, or the error */
int calc_used(void);                                    /* registers and elements in use, of MAXREG */
num *calc_el(int m, int r, int c);                      /* element of matrix m, from 0 */
#define NO_ERR (-1)
#endif
