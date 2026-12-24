/* ex.h - what the files of the EX-word layer share */
#ifndef EX_H
#define EX_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "lcd.h"
#include "../../big/big.h"

int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
int sys_findfirst(const char *, int *, char *, u32 *); int sys_findnext(int, char *, u32 *); int sys_findclose(int);

extern const struct big_env *E;

/* ex_term.c: screen, keys, touch pad, clock */
#define COLS 80
#define ROWS 25
enum { E_UP = 128, E_DOWN, E_LEFT, E_RIGHT, E_PGUP, E_PGDN, E_HOME, E_END, E_DEL = 127, E_ESC = 27, E_STOP = 256 };
struct screen { u8 ch[ROWS][COLS], at[ROWS][COLS]; int x, y, attr; };
extern struct screen S;                 /* what should be on the screen */
extern int S_shape;                     /* cursor: 0 none, 1 block (waiting for a key) */
extern bool S_edit;                     /* the editor is on: the page keys are its own, and nothing is kept for looking back */
void ex_help(const char *s);            /* other text for the line below the screen; 0: the usual one */
bool ex_open(void);                     /* key map, screen, touch pad. false: no key map, and it has said so */
void ex_close(void);
void ex_putc(int c);                    /* with BS, CR, LF, TAB and the ANSI codes that TERMIO.FTH uses */
void ex_at(int x, int y);
void ex_roll(void);                     /* the screen moves up a line */
void ex_show(void);
int ex_key(void);                       /* waits. A character, an E_ code, or E_STOP for the back key */
bool ex_key_ready(void);
extern bool ex_stop;                    /* the back key was pressed and nobody has taken it yet */
u32 ex_now(void);                       /* 1/128 seconds since midnight; never goes back while the program runs */
void ex_clock(int t[6]);                /* year, month, day, hour, minute, second */
int ex_accept(char *to, int max, bool prompt);  /* a line from the keyboard, with editing and the lines typed before. prompt: the
                                         * back key empties the line; otherwise it stops the program */

/* ex_card.c: files in \FORTH\ */
int ex_read_file(const char *name, char **data, int *size);     /* 0, or what went wrong. The caller frees data */
int ex_write_file(const char *name, const char *data, int size);
const char *ex_error(int e);
void ex_files(void);
int ex_list(const char *name);
void ex_close_files(void);

void ex_edit(const char *name);         /* ex_edit.c */
void ex_guard_init(void);
#endif
