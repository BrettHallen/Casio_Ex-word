/*
 * BIGTEST - shows that a big program works: about 400 KB in the file and 900 KB in memory, started by bigload.c.
 * It checks everything a port of a large program relies on, then keeps going for a minute with the OS's interrupts on.
 * It reads its own file from the card and writes nothing but RAM.
 */
#include "lcd.h"
#include "../sdload/oswake.h"
#include "big.h"
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);

extern const u32 table[], table_end[];         /* bigtable.S: 100,000 numbers, each made from the one before */
#define BSS_WORDS 125000
static u32 big_bss[BSS_WORDS];                 /* 500,000 bytes, zeroed by the loader */
static u8 buf[0x4000];
static const struct big_env *E;
static int failed;

static void text(int row, const char *s, u16 col) { cur c; fill(0, (u16)(4 + row * 12), 528, 12, C_BG); c.x = 0; c.y = row; puts_(&c, s, col); }
static void at(int x, int row, const char *s, u16 col) { cur c; c.x = x; c.y = row; puts_(&c, s, col); }
static void num(int x, int row, u32 v)          /* right-aligned in 9 places */
{
	char b[10]; int i = 9;
	b[9] = 0;
	do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v && i);
	while (i) b[--i] = ' ';
	at(x, row, b, C_FG);
}
static int check_table(void)
{
	const u32 *p; u32 v = 1;
	for (p = table; p < table_end; p++) { v = v * 69069 + 1; if (*p != v) return 0; }
	return table_end - table == 100000;
}
static int check_zero(void) { int i; for (i = 0; i < BSS_WORDS; i++) if (big_bss[i]) return 0; return 1; }
static int check_ram(u32 *p, u32 *end, u32 seed)
{
	u32 *q;
	for (q = p; q < end; q++) *q = (u32)q * 0x9e3779b1u ^ seed;
	for (q = p; q < end; q++) if (*q != ((u32)q * 0x9e3779b1u ^ seed)) return 0;
	return 1;
}
/* 256 bytes or more a level. Checks on the way back that nothing was lost */
static int __attribute__((noinline)) deep(int n)
{
	volatile u32 a[60]; int i, ok;
	for (i = 0; i < 60; i++) a[i] = (u32)(n * 1000 + i);
	ok = n ? deep(n - 1) : 1;
	for (i = 0; i < 60; i++) if (a[i] != (u32)(n * 1000 + i)) ok = 0;
	return ok;
}
/* the file on the card must be what is in memory (first `len` bytes). BIGTEST changes nothing in its own image */
static int check_file(u32 len)
{
	const u8 *m = (const u8 *)BIG_BASE; u32 at_ = 0; int fd = sys_open(E->path, 1), n, i, ok = 1;
	if (fd < 0) return 0;
	while (ok && at_ < len) {
		n = sys_read(fd, buf, sizeof buf);
		if (n <= 0) { ok = 0; break; }
		for (i = 0; i < n; i++) if (buf[i] != m[at_ + (u32)i]) { ok = 0; break; }
		at_ += (u32)n;
	}
	sys_close(fd);
	return ok;
}
static void result(int row, int ok) { at(50, row, ok ? "OK" : "FAILED", ok ? C_OK : C_ERR); if (!ok) failed++; }
static void __attribute__((noinline)) leave_from(int n) { volatile int keep = n; if (n) leave_from(n - 1); else E->exit(0); keep++; }

int big_main(const struct big_env *env)
{
	int secs = 0, rounds = 0, ok = 1; u8 last;
	u32 file = ((const struct big_hdr *)BIG_BASE)->file;
	E = env;
	os_wake();
	fill(0, 0, 528, 320, C_BG);
	text(0, "BIGTEST: a program outside the 30 KB window", C_TITLE);
	text(2, "Size of the file, bytes", C_FG);        num(50, 2, file);
	text(3, "Memory used with its data, bytes", C_FG); num(50, 3, (u32)env->heap - BIG_BASE);
	text(4, "Still free, bytes", C_FG);              num(50, 4, (u32)(env->heap_end - env->heap));
	text(5, "Time to load, seconds", C_FG);          num(50, 5, (u32)env->load_secs);

	text(7, "1  All of the file arrived", C_FG);          result(7, check_table());
	text(8, "2  Its data area started at zero", C_FG);    result(8, check_zero());
	text(9, "3  Its data area keeps what is written", C_FG); result(9, check_ram(big_bss, big_bss + BSS_WORDS, 0x1234567));
	text(10, "4  The free memory does too", C_FG);        result(10, check_ram((u32 *)env->heap, (u32 *)env->heap_end, 0x89abcde));
	text(11, "5  It can use 200 KB of its own stack", C_FG); result(11, deep(200 * 4));
	text(12, "6  It can read the card", C_FG);            result(12, check_file(file));
	text(13, "7  It keeps running for 60 seconds", C_FG);
	last = *RSEC;
	while (secs < 60) {
		/* the same work again and again, spread over all of the memory */
		ok = ok && check_table() && check_ram(big_bss, big_bss + BSS_WORDS, (u32)rounds) && deep(100) && check_file(0x4000);
		rounds++;
		if (*RSEC != last) { last = *RSEC; secs++; num(38, 13, (u32)(60 - secs)); if (secs == 30) os_wake(); }
	}
	at(38, 13, "         ", C_FG);
	result(13, ok);
	os_wake();
	if (failed) { text(15, "BIGTEST FAILED. Please photograph this screen.", C_ERR); }
	else { text(15, "ALL 7 CHECKS PASSED. Big programs work on this unit.", C_OK); text(16, "Please photograph this screen.", C_FG); }
	text(18, "KETTEI = exit. You should come back to the launcher.", C_HI);
	wait_key(300);
	leave_from(20);                            /* leaves from 20 calls deep, as a large program would */
	return 0;
}
