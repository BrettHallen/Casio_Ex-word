/* ex.h - what the files of the EX-word layer share */
#ifndef EX_H
#define EX_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "lcd.h"
#include "../../big/big.h"
#include "hal.h"

int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
int sys_findfirst(const char *, int *, char *, u32 *); int sys_findnext(int, char *, u32 *); int sys_findclose(int);

extern const struct big_env *E;
u32 ex_now(void);                       /* 1/128 seconds since midnight; never goes back while the program runs */
bool ex_open(void);                     /* key map, screen, touch pad. false: no key map, and it has said so */
void ex_close(void);
void ex_sound_tick(void);                /* called often */
void ex_sound_off(void);                 /* must be called before the program ends */
#endif
