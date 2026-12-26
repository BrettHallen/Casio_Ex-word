/* calc16.h - the HP-16C side of the calculator: whole numbers of 1 to 64 bits, bit operations, a floating point mode, programs.
 * No screen, keyboard or files in here. Nothing is shared with the 15C (calc.h) but the decimal numbers of num.h.
 *
 * Keys and instructions are key codes, row and column, as the 16C shows them in program mode: "g LBL A" = 43 22 11. The digits are 0-9,
 * A-F are 11-16, and in instructions .0-.9 are 50-59 and .A-.F are 60-65. ins, KEY1, KEY2 and KEY3 are those of calc.h. */
#ifndef CALC16_H
#define CALC16_H
#include "calc.h"

enum { J_DIV = 10, J_MUL = 20, J_GSB, J_GTO, J_HEX, J_DEC, J_OCT, J_BIN, J_SUB = 30, J_RS, J_SST, J_RDN, J_XY, J_BSP, J_ENT,
	J_ADD = 40, J_ON, J_F, J_G, J_STO, J_RCL, J_DOT = 48, J_CHS };
#define LINES16  203
#define NIBBLES  406            /* memory: registers from one end, the program from the other */
#define SCI16    10             /* `digits` of FLOAT . */
enum { UNSIGNED, ONES, TWOS };
enum { PEEK_NONE, PEEK_SHOW, PEEK_LINE };                       /* PEEK_LINE: the program line that SST, R/S or GSB is about to run */
struct wide { uint64_t lo; uint8_t hi; };                      /* the index register has 68 bits */
struct entry16 { bool on, point, eex, neg, eneg; uint8_t n, after, e; char d[12]; };
struct calc16 {
	uint64_t st[4], lx;             /* X Y Z T, LSTx. In floating point mode in the format of a register: see to_num */
	struct wide I;
	uint8_t nib[NIBBLES];
	uint8_t ws, sign, base, digits; /* bits, UNSIGNED..., 16 10 8 2, FLOAT 0-9 or SCI16 */
	bool flt, flag[6], nolift;
	uint8_t off;                    /* scrolled: this many digits have left the display on the right */
	ins prog[LINES16 + 1]; int16_t lines, pc;              /* pc: the line that runs next */
	int16_t ret[4]; uint8_t nret;
	bool run, stopping, prgm;
	int16_t err;                    /* -1, or the number after "Error" */
	uint8_t shift, pend, pend2; bool dot; int16_t line; uint8_t lined;      /* the half of an instruction that has been pressed */
	struct entry16 in;
	uint8_t peek; char peeked[28];  /* what the display shows while the last key is down */
};
extern struct calc16 J;

void calc16_reset(void);
int calc16_press(int key);                              /* PRESS_OK, PRESS_BAD (the key does nothing here), PRESS_ON, PRESS_FULL */
void calc16_cancel(void);                               /* drops half an instruction */
int calc16_step(void);                                  /* STEP_MORE, STEP_STOP or STEP_PAUSE, as calc_step */
void calc16_stop(void);                                 /* after the number that the program is typing */
/* the display: its 11 places, each with the . or , that follows it. to has room for 28 */
void calc16_display(char *to);
void calc16_number(char *to, uint64_t v, int base);     /* any stack value in full */
void calc16_line(char *to, int line);                   /* "001-43,22, A" */
int calc16_registers(void);
void calc16_program(const ins *p, int lines);           /* replaces the program */
int calc16_seq(const uint8_t *k, int n);                /* SEQ_KEY, SEQ_MORE or SEQ_BAD: is this an instruction? */
#endif
