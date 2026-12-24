/* ex.h - what the files of the EX-word layer share */
#ifndef EX_H
#define EX_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../../sdload/lcd.h"
#include "../../big/big.h"
#include "../core/prog.h"

int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
int sys_findfirst(const char *, int *, char *, u32 *); int sys_findnext(int, char *, u32 *); int sys_findclose(int);

/* ---- input.c: clock, keyboard, touch pad ---- */
u32 ex_now(void);                       /* 1/128 seconds since midnight; never goes back while the program runs */
bool in_open(void);                     /* false: no key map, and it has said so */
void in_close(void);
#define EV_SHIFT 0x100
#define EV_PAD   0x1000                 /* + the cell, 0-39 from the top left */
int in_event(void);                     /* a key (a K_ code of keymap.h, perhaps + EV_SHIFT), a cell of the pad, or -1. Doesn't wait */
bool in_shift(void);
enum { PAD_PLAIN, PAD_F, PAD_G, PAD_MENU, PAD_NONE };
void pad_show(int page);                /* what the pad's keys say */

/* ---- screen.c ---- */
extern const u8 face_code[4][10];       /* the 15C's keys */
extern const char *const face[3][40];   /* what is printed on them: the key itself, f, g */
void text(int x, int y, const char *s, u16 fg, u16 bg);                 /* 6 x 12, characters as in prog.h */
void text_in(int x, int y, int chars, const char *s, u16 fg, u16 bg);   /* and spaces up to that many characters */
const u8 *glyph(int ch);
void calc_screen(void);                 /* everything */
enum { SHOW_X, SHOW_RUNNING, SHOW_BLANK, SHOW_MANTISSA, SHOW_IMAGINARY, SHOW_MEM };
void calc_refresh(int what);            /* what has changed */

/* ---- card.c ---- */
#define DIR   "\\\\crd0\\RPN15\\"
#define MAXNAME 40
extern u8 card_buf[0x40000];
int card_read(const char *name);        /* into card_buf: length, or -1 */
enum { CARD_OK, CARD_MISSING, CARD_FULL, CARD_BAD };
int card_write(const char *name, const void *data, int size);
bool card_has(const char *name);
int card_list(char names[][MAXNAME + 1], int max);                      /* the program files, sorted */
#endif
