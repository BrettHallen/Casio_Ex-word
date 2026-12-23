/*
 * RAMTEST - can big programs use the 2 MB of RAM at 0x8CA00000-0x8CBFFFFF on the XD-N4800?
 * An SDBOOT program: RAMTEST.BIN goes in \HOMEBREW\ on the card. It makes no file, card or flash calls at all.
 *
 * Three steps, each locked until the one before has passed, results on screen only:
 *   1 Look           reads only. Is there data, does it change by itself, is it a second view of the RAM at 0x8C200000?
 *   2 Write test     4 KB at a time with interrupts off: save, write four patterns, check, put back, check again
 *   3 Leave pattern  fills all 2 MB and leaves it there. The next time RAMTEST starts it opens with the result
 *
 * RAM is read and written uncached (0xAC......). Before that the CPU's cached copies of the same addresses are written back
 * and dropped, so nothing the OS had in the cache is lost or lands on top of the test later.
 * Image must stay below SAVE. No .bss: everything static has an initial value.
 */
#include "lcd.h"
#define DATA __attribute__((section(".data")))
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
#include "../sdload/oswake.h"

#define BASE   0xaca00000u             /* uncached view */
#define CACHED 0x20000000u             /* BASE - CACHED = 0x8CA00000 */
#define LOWER  0x00800000u             /* with 8 MB of RAM or less, BASE - LOWER would be the same memory */
#define BLOCKS 32
#define BSIZE  0x10000u
#define CHUNK  0x1000u
#define SAVE   ((u32 *)0x74007000)     /* 4 KB: the last part of our 30 KB window */
#define W(a)   (*(volatile u32 *)(a))
#define PAT(a) ((((a) & 0x1fffffff) * 0x9e3779b1u) ^ 0x52414d54u)
#define MODEL  0x8001ff8cu             /* "C468" in the ROM header */

enum { R_MAP = 13, R_MSG = 17 };       /* text rows */
static char map[BLOCKS + 1] DATA = "????????????????????????????????";
static int passed DATA = 0;            /* highest step passed in this run */

/* ---------- screen and keys ---------- */
static void row(int r, const char *s, u16 col) { cur c; fill(0, (u16)(4 + r * 12), 528, 12, C_BG); c.x = 0; c.y = r; puts_(&c, s, col); }
static void clear_from(int r) { for (; r < 24; r++) row(r, "", C_FG); }
static void msg(int n, const char *s, u16 col) { row(R_MSG + n, s, col); }
static char *add(char *d, const char *s) { while ((*d = *s++)) d++; return d; }
static char *addhex(char *d, u32 v) { int i; for (i = 28; i >= 0; i -= 4) *d++ = "0123456789ABCDEF"[(v >> i) & 15]; *d = 0; return d; }
static char *addnum(char *d, u32 v)
{
	static const u32 p[] = { 1000000, 100000, 10000, 1000, 100, 10, 1 }; int i, on = 0;
	for (i = 0; i < 7; i++) { int n = 0; while (v >= p[i]) { v -= p[i]; n++; } if (n || on || i == 6) { *d++ = (char)('0' + n); on = 1; } }
	*d = 0; return d;
}
static void draw_cell(int i)
{
	cur c; char ch = map[i];
	c.x = 12 + (i & 15) * 2; c.y = R_MAP + (i >> 4);
	putc_(&c, ch, ch == '!' || ch == 'X' ? C_ERR : ch == '?' ? C_DIM : C_OK);
}
static void draw_map(void)
{
	int i;
	row(R_MAP - 1, "Memory map: one letter = 64 KB", C_TITLE);
	row(R_MAP, "8CA00000", C_DIM); row(R_MAP + 1, "8CB00000", C_DIM);
	for (i = 0; i < BLOCKS; i++) draw_cell(i);
}
static void set_cell(int i, char ch) { map[i] = ch; draw_cell(i); }

enum { K_NONE, K_UP, K_DOWN, K_OK };
static int raw_key(void) { u16 v = KEYSC[3]; return v & (1 << 14) ? K_UP : v & (1 << 7) ? K_DOWN : v & (1 << 6) ? K_OK : K_NONE; }
/* waits for all keys up, a press and its release. K_NONE after `secs` seconds */
static int get_key(int secs)
{
	int k, s = 0; u8 last = *RSEC; u32 i;
	while (raw_key()) if (*RSEC != last) { last = *RSEC; if (++s >= secs) return K_NONE; }
	for (i = 0; i < 0x8000; i++) if (raw_key()) i = 0;
	while (!(k = raw_key())) if (*RSEC != last) { last = *RSEC; if (++s >= secs) return K_NONE; }
	while (raw_key()) if (*RSEC != last) { last = *RSEC; if (++s >= secs) return K_NONE; }
	os_wake();
	return k;
}

/* ---------- memory ---------- */
static u32 irq_off(void) { u32 s; __asm__ volatile ("stc sr,%0" : "=r"(s)); __asm__ volatile ("ldc %0,sr" : : "r"(s | 0xf0) : "memory", "t"); return s; }
static void irq_back(u32 s) { __asm__ volatile ("ldc %0,sr" : : "r"(s) : "memory", "t"); }
/* write back and drop the cached copies of n bytes at uncached address a (ocbp @r1) */
static void purge(u32 a, u32 n)
{
	register u32 p __asm__("r1") = a - CACHED; u32 end = p + n;
	for (; p < end; p += 32) __asm__ volatile (".word 0x01a3" : : "r"(p) : "memory");
	SYNCO();
}
static u32 block(int i) { return BASE + ((u32)i << 16); }

/* is a (uncached) the same memory as a - LOWER? Changes one word for a moment, with interrupts off */
static int mirrored(u32 a)
{
	u32 s = irq_off(), lo, hi, r;
	purge(a, 32); purge(a - LOWER, 32);
	lo = W(a - LOWER); hi = W(a);
	W(a) = ~lo; SYNCO();
	r = W(a - LOWER) != lo;
	W(a) = hi; SYNCO();
	irq_back(s);
	return r;
}

static int longest(char good, int *at)
{
	int i, n = 0, best = 0;
	for (i = 0; i < BLOCKS; i++) { n = map[i] == good ? n + 1 : 0; if (n > best) { best = n; *at = i - n + 1; } }
	return best;
}

/* ---------- step 1 ---------- */
static u32 sum_block(u32 a, int *blank)
{
	u32 e = a + BSIZE, s = 0, first = W(a), v, same = 1;
	purge(a, BSIZE);
	for (; a < e; a += 4) { v = W(a); s = ((s << 1) | (s >> 31)) + v; if (v != first) same = 0; }
	*blank = (int)same;
	return s;
}
static void look(void)
{
	u32 *sum = SAVE, a; int i, t, blank, bad = 0, all_blank = 1; u32 differ = 0; u8 last; char b[70];
	msg(0, "Looking (nothing is written). About 15 seconds...", C_FG);
	for (i = 0; i < BLOCKS; i++) { sum[i] = sum_block(block(i), &blank); set_cell(i, blank ? '.' : 'd'); if (!blank) all_blank = 0; }
	for (a = BASE; a < BASE + BLOCKS * BSIZE; a += 64) if (W(a) != W(a - LOWER)) differ++;
	for (t = 0; t < 10; t++) {
		last = *RSEC; while (*RSEC == last) ;
		for (i = 0; i < BLOCKS; i++) if (map[i] != '!' && sum_block(block(i), &blank) != sum[i]) { set_cell(i, '!'); bad++; }
	}
	passed = 0;
	if (bad) {
		addnum(add(b, "NOT USABLE AS IT IS: blocks that changed by themselves: "), (u32)bad);
		msg(0, b, C_ERR); msg(1, "Something is using this memory. Please photograph this screen.", C_FG);
	} else if (!all_blank && differ < 512) {     /* of 32768 places compared */
		msg(0, "NOT USABLE: this looks like a second view of lower memory.", C_ERR); msg(1, "Please photograph this screen.", C_FG);
	} else {
		passed = 1;
		msg(0, "STEP 1 OK: nothing changed in 10 seconds. Step 2 is unlocked.", C_OK);
		msg(1, "(. = blank   d = has data, which is fine   ! = changed)", C_DIM);
	}
}

/* ---------- step 2 ---------- */
static u32 errors DATA = 0, bad_at DATA = 0, bad_want DATA = 0, bad_got DATA = 0;
static void check(u32 a, u32 want)
{
	u32 got = W(a);
	if (got != want && !errors++) { bad_at = a - CACHED; bad_want = want; bad_got = got; }
}
static u32 pattern(int k, u32 a) { return k == 0 ? 0x55555555 : k == 1 ? 0xaaaaaaaa : k == 2 ? PAT(a) : ~PAT(a); }
static void test_chunk(u32 a)
{
	u32 i, s = irq_off(); int k;
	purge(a, CHUNK);
	for (i = 0; i < CHUNK; i += 4) SAVE[i >> 2] = W(a + i);
	for (k = 0; k < 4; k++) {
		for (i = 0; i < CHUNK; i += 4) W(a + i) = pattern(k, a + i);
		SYNCO();
		for (i = 0; i < CHUNK; i += 4) check(a + i, pattern(k, a + i));
	}
	for (i = 0; i < CHUNK; i += 4) W(a + i) = SAVE[i >> 2];
	SYNCO();
	for (i = 0; i < CHUNK; i += 4) check(a + i, SAVE[i >> 2]);
	irq_back(s);
}
static void show_error(void)
{
	char b[70], *p = addhex(add(b, "First error at "), bad_at);
	p = addhex(add(p, ": wrote "), bad_want); addhex(add(p, ", read "), bad_got);
	msg(1, b, C_FG); msg(2, "Please photograph this screen.", C_FG);
}
static void write_test(void)
{
	int i; u32 a, before;
	errors = 0;
	msg(0, "Checking that this isn't a second view of lower memory...", C_FG);
	for (i = 0; i < BLOCKS; i++)
		if (mirrored(block(i) + 0x7c0)) {
			passed = 0; msg(0, "NOT USABLE: this is a second view of lower memory.", C_ERR);
			msg(1, "Stopped before the write test. Please photograph this screen.", C_FG); return;
		}
	msg(0, "Writing and restoring. If it freezes, note where the > is.", C_FG);
	for (i = 0; i < BLOCKS; i++) map[i] = '?';
	draw_map();
	for (i = 0; i < BLOCKS; i++) {
		set_cell(i, '>');
		before = errors;
		for (a = block(i); a < block(i) + BSIZE; a += CHUNK) test_chunk(a);
		set_cell(i, errors == before ? 'o' : 'X');
	}
	if (errors) { passed = 0; msg(0, "NOT USABLE: some memory did not keep what was written.", C_ERR); show_error(); return; }
	passed = 2;
	msg(0, "STEP 2 OK: all 2 MB works, and its contents were put back.", C_OK);
	msg(1, "Step 3 is unlocked. It shows whether the OS leaves it alone.", C_FG);
}

/* ---------- step 3 ---------- */
static int done3 DATA = 0;             /* step 3 has just finished */
static u32 changed DATA = 0, chg_first DATA = 0, chg_last DATA = 0, kept DATA = 0;
static void compare(int show)
{
	int i; u32 a, n;
	changed = kept = 0;
	for (i = 0; i < BLOCKS; i++) {
		purge(block(i), BSIZE);
		for (n = 0, a = block(i); a < block(i) + BSIZE; a += 4) {
			if (W(a) == PAT(a)) kept++;
			else { if (!changed++) chg_first = a - CACHED; chg_last = a - CACHED; n++; }
		}
		if (show) set_cell(i, n ? '!' : '='); else map[i] = n ? '!' : '=';
	}
}
static void report(const char *when)
{
	char b[70], *p; int n, at = 0;
	if (!changed) { p = add(b, "USABLE: all 2 MB unchanged "); add(p, when); msg(0, b, C_OK); msg(1, "", C_FG); msg(2, "", C_FG); return; }
	p = addnum(add(b, "PARTLY CHANGED "), changed); p = add(p, " words, "); p = addhex(p, chg_first); p = add(p, " to "); addhex(p, chg_last);
	msg(0, b, C_ERR);
	n = longest('=', &at);
	if (n) { p = addnum(add(b, "Longest unchanged stretch: "), (u32)n << 6); p = add(p, " KB from "); addhex(p, block(at) - CACHED); msg(1, b, n >= 8 ? C_OK : C_FG); }
	else msg(1, "No 64 KB block is completely unchanged.", C_FG);
	msg(2, "Please photograph this screen.", C_FG);
}
static void leave_pattern(void)
{
	int i, k; u32 a;
	msg(0, "Filling 2 MB...", C_FG);
	for (i = 0; i < BLOCKS; i++) map[i] = '?';
	draw_map();
	for (i = 0; i < BLOCKS; i++) {
		set_cell(i, '>');
		purge(block(i), BSIZE);
		for (a = block(i); a < block(i) + BSIZE; a += 4) W(a) = PAT(a);
	}
	SYNCO();
	compare(1);
	if (changed) { passed = 0; report("right after filling"); return; }
	for (k = 0; k < 120; k++) {
		u8 last = *RSEC;
		if (k % 30 == 0) {
			char b[70];
			os_wake();
			add(addnum(add(b, "Pattern written. Watching it: "), (u32)(120 - k)), " seconds left. Please wait...");
			msg(0, b, C_FG);
		}
		while (*RSEC == last) ;
		if (k % 30 == 29) { compare(1); if (changed) { report("while RAMTEST was running"); return; } }
	}
	msg(0, "STEP 3 OK: the pattern held for 2 minutes while RAMTEST ran.", C_OK);
	msg(1, "One check is left. Press KETTEI now to exit this program,", C_HI);
	msg(2, "then start RAMTEST again. It opens with the result.", C_HI);
	msg(3, "No RESET and no battery change before that: they erase it.", C_FG);
	done3 = 1;
}
/* the first screen when an earlier run's pattern is found. Returns the key that was pressed */
static int result(void)
{
	char b[70], *p; int at = 0, n = longest('=', &at);
	fill(0, 0, 528, 320, C_BG);
	row(0, "RAMTEST RESULT: what happened to the pattern from step 3", C_TITLE);
	if (!changed) {
		row(2, "GOOD: all 2 MB is unchanged. Nothing else has used it.", C_OK);
		row(4, "What to do next:", C_FG);
		row(5, "- If you have not used the dictionary since step 3: exit, use", C_FG);
		row(6, "  it for a few minutes, then start RAMTEST once more.", C_FG);
		row(7, "- If you have: the test is finished, and the memory is USABLE.", C_FG);
	} else {
		if (n >= 8) row(2, "PARTLY CHANGED since step 3, but enough is left for a BASIC.", C_OK);
		else row(2, "OVERWRITTEN since step 3: no 512 KB stretch is left.", C_ERR);
		p = addnum(add(b, "Longest unchanged stretch: "), (u32)n << 6); p = add(p, " KB");
		if (n) addhex(add(p, " from "), block(at) - CACHED);
		row(4, b, C_FG);
		p = addnum(add(b, "Changed: "), changed); p = add(p, " words, "); p = addhex(p, chg_first); p = add(p, " to "); addhex(p, chg_last);
		row(5, b, C_FG);
		row(7, "The test is finished. Please photograph this screen.", C_FG);
		if (n < 8) row(8, "A BASIC could still work, but must be loaded again each time.", C_FG);
	}
	draw_map();
	row(R_MAP + 2, "(= unchanged   ! changed)", C_DIM);
	msg(1, "KETTEI = exit   Up or Down = open the test menu", C_HI);
	return get_key(300);
}

/* ---------- menu ---------- */
static const char *const item[] = { "1  Look only (writes nothing)", "2  Write test (puts everything back)", "3  Fill it and leave it (old contents are lost)", "Exit" };
static void draw_menu(int sel)
{
	int i; char b[70];
	for (i = 0; i < 4; i++) {
		add(add(add(b, i == sel ? " > " : "   "), item[i]), i < 3 && i > passed ? "   [locked]" : "");
		row(6 + i, b, i == sel ? C_HI : i < 3 && i > passed ? C_DIM : C_FG);
	}
}
static int confirm(const char *a, const char *b)
{
	int k;
	clear_from(R_MSG);
	msg(0, a, C_ERR); msg(1, b, C_FG); msg(2, "KETTEI = go ahead   Up or Down = cancel", C_HI);
	k = get_key(60);
	clear_from(R_MSG);
	if (k != K_OK) msg(0, "Cancelled. Nothing was written.", C_FG);
	return k == K_OK;
}

int __attribute__((section(".text.entry"))) entry(u32 *os_arg, u32 dispatcher)
{
	int sel = 0, k, none = 0; u32 here = (u32)&k & 0x1fffffff;
	(void)os_arg; (void)dispatcher;
	os_wake();
	fill(0, 0, 528, 320, C_BG);
	row(0, "RAMTEST: is the 2 MB at 8CA00000-8CBFFFFF free to use?", C_TITLE);
	if (W(MODEL) != 0x43343638) {                      /* "C468" */
		row(2, "This test is only for the XD-N4800 (C468).", C_ERR); row(3, "Nothing was tested. Press KETTEI to leave.", C_FG);
		get_key(60); return -2;
	}
	if (here >= (BASE & 0x1fffffff) && here < (BASE & 0x1fffffff) + BLOCKS * BSIZE) {
		row(2, "NOT USABLE: the OS keeps its stack in this memory.", C_ERR); row(3, "Nothing was tested. Press KETTEI to leave.", C_FG);
		get_key(60); return -2;
	}
	msg(0, "Looking for a pattern left by an earlier run...", C_FG);
	compare(0);
	if (kept > 256) {
		k = result();
		if (k == K_OK || k == K_NONE) return -2;
		fill(0, 0, 528, 320, C_BG);
		row(0, "RAMTEST: is the 2 MB at 8CA00000-8CBFFFFF free to use?", C_TITLE);
	} else none = 1;
	row(1, "It never writes to the flash or the SD card.", C_FG);
	row(2, "Steps 2 and 3 write to RAM and MAY FREEZE the unit.", C_ERR);
	row(3, "If it freezes: press RESET, or take the batteries out.", C_ERR);
	row(4, "Up/Down = choose   KETTEI = run", C_DIM);
	for (k = 0; k < BLOCKS; k++) { int blank = 0; if (none) sum_block(block(k), &blank); map[k] = !none ? '?' : blank ? '.' : 'd'; }
	draw_map();
	clear_from(R_MSG);
	if (none) {
		char b[70];
		add(addnum(add(b, "NO PATTERN FOUND: "), kept), " of 524288 words match.");
		msg(0, b, C_HI);
		msg(1, "First time? That is normal. Start with step 1.", C_FG);
		msg(2, "Did step 3 say OK last time? Then something wiped it after you", C_FG);
		msg(3, "chose Exit. Please photograph this screen. A BASIC could still", C_FG);
		msg(4, "work, but must be loaded again each time it is started.", C_FG);
		msg(5, "(map: . = blank   d = has data)", C_DIM);
	} else msg(0, "Doing the tests again: start with step 1.", C_FG);
	for (;;) {
		draw_menu(sel);
		k = get_key(300);
		if (k == K_NONE) return -2;
		if (k == K_UP) { sel = (sel + 3) & 3; continue; }
		if (k == K_DOWN) { sel = (sel + 1) & 3; continue; }
		if (sel == 3) return -2;
		if (sel > passed) { clear_from(R_MSG); msg(0, "Locked: do the step before it first.", C_FG); continue; }
		if (sel == 0) { clear_from(R_MSG); look(); }
		else if (sel == 1) { if (confirm("This writes to RAM and may freeze the unit.", "It changes 4 KB at a time and puts it straight back.")) write_test(); }
		else if (confirm("This overwrites 2 MB of RAM for good. The unit may misbehave", "or freeze until RESET. Save anything you need first.")) { leave_pattern(); if (done3) { done3 = 0; sel = 3; } }
	}
}
