/* prog.h - program files (.15c and .16c, as Torsten Manz's HP-15C Simulator and JRPN write them) and the names of the instructions */
#ifndef PROG_H
#define PROG_H
#include "calc16.h"

extern bool m16;                                        /* which calculator: false = 15C (C), true = 16C (J). Everything here is about that one */

/* In names and texts, characters 32-126 are ASCII; from 128 up they are those of code page 437; and these are our own: */
enum { G_NE = 1, G_MEAN, G_YHAT, G_INVERSE, G_TIMES, G_SWAP, G_POWX, G_DELTA, G_INTEG = 11 };    /* ≠  x̄  ŷ  ⁻¹  ×  ≷  ˣ  Δ  ∫ */
void prog_name(char *to, ins i);                        /* "LBL A"; up to 15 characters */

#define DOCMAX 8192
extern char prog_doc[DOCMAX];                           /* title, description and labels: the file's own # lines, in UTF-8 */
/* reads a file into the program memory. 0, or the number of the text line that is wrong (-1: no program in it). On an error nothing changes */
int prog_import(const uint8_t *file, int len);
int prog_export(char *to, int max);                     /* length, or -1 when it doesn't fit */
/* the next line of prog_doc in the characters above, without HTML. *kind: 'T' title, 'D' description, 'L' label, 'R' register, 'F' flag.
 * from: 0 at first, then what the last call returned; 0 = no more */
int prog_text(int from, char *kind, char *to, int max);
int utf8_next(const char **p);
int to_glyph(int unicode);
#endif
