/*
 * BENCH - measures the speed of an EX-word, so that models can be compared.
 * An SDBOOT program: BENCH.BIN goes in \HOMEBREW\ on the card. Takes about half a minute and then shows the results, which it
 * also adds as one line to \\crd0\BENCH.CSV. What each number means: README.md.
 *
 * What it touches: it writes to the screen, to its own 30 KB window, and to three files on the card (BENCH.CSV, and BENCH.TMP
 * and BENCH.BAK, which it deletes again). It only READS other RAM, the flash and the clock registers. No OS addresses are used, so
 * there is nothing to add for a new model except its name.
 * Nothing can loop for ever: every test stops after a time, and also when the clock stops.
 *
 * After changing anything in a test, raise VERSION: results are only comparable between equal versions. RELEASE is for other changes.
 * Image must stay below BUF. No .bss: everything static has an initial value.
 */
#include "lcd.h"
#define DATA __attribute__((section(".data")))
#define NOINLINE __attribute__((noinline, aligned(16)))      /* aligned, so that changes elsewhere don't move a test's loops */
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
#include "../sdload/oswake.h"
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
int sys_seek(int, int, int);

#define VERSION "1"
#define RELEASE VERSION ".1"
#define BUF     0x74004000u            /* 16 KB: the second half of our window */
#define BUFSZ   0x4000
#define BLOCK   4096
#define TMPSZ   (256 * 1024)           /* size of the card test file */
#define W(a)    (*(volatile u32 *)(a))
#define ROM_ID  ((const volatile char *)0x8001ff80)    /* "CASIODICS04R" "Cnnn" */
#define OSRAM   0x8c100000u            /* 512 KB of the OS's RAM, only read */
#define OSROM   0x80020000u            /* 512 KB of the OS in flash, only read */
#define BIG     0x80000u

static const char csv_path[] = "\\\\crd0\\BENCH.CSV", bak_path[] = "\\\\crd0\\BENCH.BAK", tmp_path[] = "\\\\crd0\\BENCH.TMP";

/* The models we have. Only the name on the screen and in the file depends on this */
static const struct { char code[5], name[12]; } model[] = {
	{ "C104", "XD-A4800" }, { "C163", "XD-B6800" }, { "C419", "XD-D5900MED" }, { "C423", "XD-D6100" }, { "C425", "XD-D4850" }, { "C468", "XD-N4800" }
};
#define NMODEL ((int)(sizeof model / sizeof model[0]))

/* Everything but the tests is built small. The tests, and the drawing code from lcd.h that they use, must stay at -O2 */
#pragma GCC push_options
#pragma GCC optimize ("Os")

/* ---------- results ---------- */
enum { CLOCK, SIEVE, CRC, MATHS, COPY, RAMRD, RAMWR, FLASH, FILL, FILLNW, TEXT, CARDWR, CARDRD, CARDSM, NTEST };
#define NONE 0xffffffffu               /* not measured */
static const struct { u8 row; const char *name, *unit, *csv; } test[NTEST] = {
	{ 3,  "Clock, measured",      "MHz",      "clock_mhz" },
	{ 4,  "Sieve",                "runs/s",   "sieve_runs_s" },
	{ 5,  "CRC-32",               "KB/s",     "crc32_kb_s" },
	{ 6,  "Multiply + divide",    "1000/s",   "muldiv_1000_s" },
	{ 8,  "Copy in cache",        "MB/s",     "cache_copy_mb_s" },
	{ 9,  "RAM read",             "MB/s",     "ram_read_mb_s" },
	{ 10, "RAM write",            "MB/s",     "ram_write_mb_s" },
	{ 11, "Flash read",           "MB/s",     "flash_read_mb_s" },
	{ 13, "Fill the screen",      "times/s",  "fill_fps" },
	{ 14, "Fill, no waiting",     "times/s",  "fill_nowait_fps" },
	{ 15, "Text",                 "chars/s",  "text_chars_s" },
	{ 17, "Write, 4 KB blocks",   "KB/s",     "card_write_kb_s" },
	{ 18, "Read, 4 KB blocks",    "KB/s",     "card_read_kb_s" },
	{ 19, "Small reads, 512 B",   "reads/s",  "card_small_reads_s" }
};
static u32 res[NTEST] DATA = { 1 };    /* ten times the value */
/* The score: each result divided by the one of our XD-N4800 (its first run, 2026-12-23), combined as a weighted geometric mean, times 100.
 * Weights: CPU 40 %, memory 20 %, screen 30 %, card 10 %, shared equally by the tests in a group; here times 3, to get whole numbers.
 * Not counted: the clock and the copy in cache (they repeat what the CPU tests say) and the fill without waiting (may not work everywhere).
 * Changing any of this makes new scores differ from the ones already in people's files. */
enum { G_ALL, G_CPU, G_MEM, G_SCREEN, G_CARD, NSCORE };
static const struct { u8 group, weight; u32 ref; } part[NTEST] = {
	{ G_CPU, 0, 1 },     { G_CPU, 40, 2300 },    { G_CPU, 40, 7250 },   { G_CPU, 40, 6253 },
	{ G_MEM, 0, 1 },     { G_MEM, 20, 315 },     { G_MEM, 20, 553 },    { G_MEM, 20, 77 },
	{ G_SCREEN, 45, 220 }, { G_SCREEN, 0, 1 },   { G_SCREEN, 45, 184960 },
	{ G_CARD, 10, 10570 }, { G_CARD, 10, 19935 }, { G_CARD, 10, 14125 }
};
static const struct { u8 row; const char *csv; } group[NSCORE] = {
	{ 0, "score" }, { 2, "score_cpu" }, { 7, "score_memory" }, { 12, "score_screen" }, { 16, "score_card" }
};
enum { X_SET, X_BUS, X_RAM, X_FRQ0, X_FRQ1, X_PLL, X_FLL, X_PVR, X_PRR, NX };
static u32 ex[NX] DATA = { 1 };        /* clock settings in 0.1 MHz, RAM in MB, raw registers */
static char id[5] DATA = "????";
static const char *name DATA = "";
static const char *card_note DATA = "";

/* ---------- text ---------- */
static char *add(char *d, const char *s) { while ((*d = *s++)) d++; return d; }
static char *addhex(char *d, u32 v) { int i; for (i = 28; i >= 0; i -= 4) *d++ = "0123456789ABCDEF"[(v >> i) & 15]; *d = 0; return d; }
static char *addnum(char *d, u32 v)
{
	static const u32 p[] = { 1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10, 1 }; int i, on = 0;
	for (i = 0; i < 10; i++) { int n = 0; while (v >= p[i]) { v -= p[i]; n++; } if (n || on || i == 9) { *d++ = (char)('0' + n); on = 1; } }
	*d = 0; return d;
}
/* v = ten times the value: 1234 -> 123.4 */
static char *addten(char *d, u32 v) { d = addnum(d, v); d[1] = 0; d[0] = d[-1]; d[-1] = '.'; if (v < 10) { d[1] = d[0]; d[0] = '.'; d[-1] = '0'; d[2] = 0; return d + 2; } return d + 1; }
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void at(int x, int y, const char *s, u16 fg) { cur c; c.x = x; c.y = y; while (*s && c.x < 65) putc_(&c, *s++, fg); }     /* 65 characters fit */
static void row(int r, const char *s, u16 col) { fill(0, (u16)(4 + r * 12), 528, 12, C_BG); at(1, r, s, col); }

static void draw_test(int i, int now)
{
	char b[16]; int r = test[i].row;
	row(r, "", C_FG);
	at(2, r, test[i].name, now ? C_HI : C_FG);
	if (now) { at(26, r, "running...", C_HI); return; }
	if (i == CARDWR) at(44, r, card_note, C_ERR);
	if (res[i] == NONE) { at(33, r, "-", C_DIM); return; }
	addten(b, res[i]);
	at(34 - slen(b), r, b, C_HI); at(35, r, test[i].unit, C_DIM);
	if (i == CLOCK && ex[X_SET]) { addten(add(b, "set to "), ex[X_SET]); at(44, r, b, C_DIM); at(56, r, "MHz", C_DIM); }
}
static u32 score(const u32 *r, int g);
/* the score of group g in its heading, once its tests are done */
static void draw_score(int g)
{
	char b[12]; u32 v = score(res, g);
	if (v == NONE) add(b, "-"); else addnum(b, v);
	at(34 - slen(b), group[g].row, b, C_TITLE); at(35, group[g].row, "score", C_TITLE);
}
/* the overall score, five times the normal size, in the empty space on the right */
static void draw_big(void)
{
	char b[12]; int i, r, x, y, k, x0; u32 v = score(res, G_ALL);
	if (v == NONE) add(b, "-"); else addnum(b, v);
	at(48, 7, "OVERALL SCORE", C_TITLE);
	x0 = 440 - slen(b) * 20;
	for (i = 0; b[i] && i < 4; i++) {
		const u8 *g = &font8x12[(b[i] - 0x20) * 12];
		win((u16)(x0 + i * 40), 106, 40, 60);
		for (r = 0; r < 12; r++) for (y = 0; y < 5; y++) for (x = 7; x >= 0; x--) for (k = 0; k < 5; k++) lw((g[r] >> x) & 1 ? C_HI : C_BG);
	}
	at(47, 14, v == NONE ? "a test is missing" : "XD-N4800 = 100", C_DIM);
}
static void draw_all(int done)         /* the tests before number `done` have results */
{
	char b[70], *p; int i;
	fill(0, 0, 528, 320, C_BG);
	p = add(b, "BENCH " RELEASE "    "); p = add(p, name); p = add(p, "  (firmware "); p = add(p, id); add(p, ")");
	row(0, b, C_TITLE);
	row(2, "CPU", C_TITLE); row(7, "MEMORY", C_TITLE); row(12, "SCREEN", C_TITLE); row(16, "SD CARD", C_TITLE);
	for (i = 0; i < NTEST; i++) if (i < done) draw_test(i, 0); else at(2, test[i].row, test[i].name, C_DIM);
	for (i = G_CPU; i < G_CARD; i++) if (done >= CARDWR) draw_score(i);
	p = add(b, "RAM fitted: ");
	if (ex[X_RAM]) { p = addnum(p, ex[X_RAM]); p = add(p, " MB"); } else p = add(p, "could not tell");
	add(p, "    Room for a program: 30 KB");
	row(20, b, C_FG);
}

/* ---------- time ---------- */
/* The clock chip, which runs from its own 32768 Hz crystal whatever the CPU's speed is: a counter of 1/128 s, seconds and minutes (BCD) */
#define R64CNT ((volatile u8 *)0xa413fec0)
#define RMIN   ((volatile u8 *)0xa413fec4)
#define HOUR   460800u                 /* ticks */
static u32 bcd(u8 v) { u32 t = (v >> 4) & 7; return (t << 3) + (t << 1) + (v & 15); }
static u32 once(void) { u32 m = bcd(*RMIN), s = bcd(*RSEC); return (((m << 6) - (m << 2) + s) << 7) + (*R64CNT & 127); }
static u32 now(void) { u32 a, b = once(); int i = 0; do { a = b; b = once(); } while (a != b && ++i < 100); return b; }
static u32 since(u32 t0) { u32 t = now(); return t >= t0 ? t - t0 : t + HOUR - t0; }
/* waits for the next tick. 0 if the clock doesn't run */
static int next_tick(void) { u8 a = *R64CNT; u32 i; for (i = 0; i < 0x200000; i++) if (*R64CNT != a) return 1; return 0; }
static u32 start(void) { next_tick(); return now(); }
static void pause_(u32 ticks) { u32 t = start(), i; for (i = 0; since(t) < ticks && i < 0x200000; i++) ; }
/* does the 1/128 s counter count 128 to a second? */
static int clock_ok(void)
{
	u32 i, n = 0; u8 s, a;
	if (!next_tick()) return 0;
	for (i = 0, s = *RSEC; *RSEC == s; i++) if (i > 0x4000000) return 0;
	for (i = 0, s = *RSEC, a = *R64CNT; *RSEC == s; i++) {
		u8 v = *R64CNT;
		if (v != a) { a = v; n++; }
		if (i > 0x4000000) return 0;
	}
	return n >= 126 && n <= 129;
}

/* a * b / c, rounded, with a 64-bit product; c below 2^31. The SH-4A has no divide instruction and this toolchain's libgcc lacks the routine */
static u32 muldiv(u32 a, u32 b, u32 c)
{
	unsigned long long p = (unsigned long long)a * b; u32 hi = (u32)(p >> 32), lo = (u32)p, r = 0, q = 0; int i;
	if (!c) return 0;
	for (i = 0; i < 64; i++) {
		r = r << 1 | hi >> 31; hi = hi << 1 | lo >> 31; lo <<= 1; q <<= 1;
		if (r >= c) { r -= c; q |= 1; }
	}
	return q + (r >= c - r);
}
/* ten times (n units in t ticks) per second, in steps of `per` units */
static u32 rate(u32 n, u32 t, u32 per) { return muldiv(n, 1280, muldiv(t ? t : 1, per, 1)); }

/* log2(v) in 1/65536ths, v > 0 */
static int lg(u32 v)
{
	int e = 31, i;
	while (!(v >> 31)) { v <<= 1; e--; }
	for (i = 0; i < 16; i++) {                                     /* squaring the 1.xxx part gives one more bit each time */
		v = (u32)((unsigned long long)v * v >> 32); e <<= 1;
		if (v >> 31) e |= 1; else v <<= 1;
	}
	return e;
}
/* the score of a group, or G_ALL, from results r; NONE if one of its tests has no result */
static u32 score(const u32 *r, int g)
{
	int i, sum = 0, weights = 0; u32 v = 0, bit;
	for (i = 0; i < NTEST; i++) {
		int w = part[i].weight;
		if (!w || (g != G_ALL && part[i].group != g)) continue;
		if (r[i] == NONE || !r[i]) return NONE;
		sum += w * (lg(r[i]) - lg(part[i].ref)); weights += w;
	}
	/* the largest v (1000 = the XD-N4800) whose own logarithm doesn't pass the mean */
	for (bit = 1 << 17; bit; bit >>= 1) if (weights * (lg(v | bit) - lg(1000)) <= sum) v |= bit;
	return muldiv(v, 1, 10);
}

/* runs f for about `ticks`; each call does `units` */
static u32 measure(void (*f)(void), u32 units, u32 per, u32 ticks)
{
	u32 n = 0, t = 0, last, stuck = 0, t0 = start();
	do { f(); n++; last = t; t = since(t0); stuck = t == last ? stuck + 1 : 0; } while (t < ticks && stuck < 3000);
	if (stuck == 3000) return NONE;                                /* the clock stopped */
	return t ? rate(muldiv(n, units, 1), t, per) : NONE;
}

#pragma GCC pop_options

/* ---------- CPU ---------- */
static volatile u32 sink DATA = 1;     /* results go here, so the compiler can't leave the work out */

/* 100 x 1000 additions that each need the one before, so the CPU can only do one per clock cycle */
static NOINLINE void t_clock(void)
{
	u32 v = 0, n = 100;
	__asm__ volatile ("1:\n\t.rept 1000\n\tadd #1,%0\n\t.endr\n\tdt %1\n\tbt 2f\n\tbra 1b\n\tnop\n2:" : "+r"(v), "+r"(n) : : "t");
	sink = v;
}
/* the primes up to 16384, from the classic BYTE magazine benchmark: byte reads and writes, all inside the CPU's cache */
static NOINLINE void t_sieve(void)
{
	u8 *f = (u8 *)BUF; int i, k, p, n = 0;
	for (i = 0; i < 8192; i++) f[i] = 1;
	for (i = 0; i < 8191; i++) if (f[i]) { p = i + i + 3; for (k = i + p; k < 8191; k += p) f[k] = 0; n++; }
	sink = (u32)n;
}
/* CRC-32 of 1 KB, one bit at a time: shifts, exclusive-ors and branches */
static NOINLINE void t_crc(void)
{
	const u8 *p = (const u8 *)BUF; u32 c = 0xffffffff; int i, b;
	for (i = 0; i < 1024; i++) { c ^= p[i]; for (b = 0; b < 8; b++) c = c & 1 ? c >> 1 ^ 0xedb88320 : c >> 1; }
	sink = c;
}
/* 100 x multiply (32 x 32 -> 64 bits), then divide 32 by 16 bits with the CPU's divide steps */
static NOINLINE void t_maths(void)
{
	u32 x = 12345, s = 0; int i;
	for (i = 0; i < 100; i++) {
		unsigned long long m = (unsigned long long)x * 1664525u; u32 q, r = 0, d = 1000 + (u32)i;
		x = (u32)m + 1013904223u; s += (u32)(m >> 32); q = x;
		__asm__ volatile ("div0u\n\t.rept 32\n\trotcl %0\n\tdiv1 %2,%1\n\t.endr\n\trotcl %0" : "+r"(q), "+r"(r) : "r"(d) : "t");
		s ^= q;
	}
	sink = s;
}

/* ---------- memory ---------- */
/* 4 KB to 4 KB, four bytes at a time; both fit in the cache */
static NOINLINE void t_copy(void)
{
	const u32 *s = (const u32 *)BUF, *e = s + 1024; volatile u32 *d = (volatile u32 *)(BUF + 4096);
	for (; s < e; s += 8, d += 8) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3]; d[4] = s[4]; d[5] = s[5]; d[6] = s[6]; d[7] = s[7]; }
}
static void read_big(u32 a)            /* 512 KB, far more than the cache holds */
{
	const volatile u32 *p = (const volatile u32 *)a, *e = p + BIG / 4; u32 s = 0;
	for (; p < e; p += 8) { s += p[0]; s += p[1]; s += p[2]; s += p[3]; s += p[4]; s += p[5]; s += p[6]; s += p[7]; }
	sink = s;
}
static NOINLINE void t_ramrd(void) { read_big(OSRAM); }
static NOINLINE void t_flash(void) { read_big(OSROM); }
/* our own 16 KB, each 32 bytes pushed out of the cache to the RAM chip at once. movca.l: don't read the old contents first */
static NOINLINE void t_ramwr(void)
{
	register volatile u32 *p __asm__("r1") = (volatile u32 *)BUF; register u32 v __asm__("r0") = 0x5a5a5a5a;
	for (; (u32)p < BUF + BUFSZ; p += 8) {
		__asm__ volatile ("movca.l %1,@%0" : : "r"(p), "z"(v) : "memory");
		p[1] = v; p[2] = v; p[3] = v; p[4] = v; p[5] = v; p[6] = v; p[7] = v;
		__asm__ volatile ("ocbp @%0" : : "r"(p) : "memory");
	}
	SYNCO();
}
/* RAM chip size in MB, found without writing: the addresses after the end of the chip show its start again. 0 = no repeat seen */
static u32 ram_size(void)
{
	u32 mb, a, v, n, same;
	for (mb = 4; mb <= 32; mb <<= 1) {
		n = same = 0;
		for (a = 0xac000000; a < 0xac200000; a += 1020) { v = W(a); if (v && v != 0xffffffff) { n++; if (W(a + (mb << 20)) == v) same++; } }
		if (n >= 100 && (same << 3) > (n << 3) - n) return mb;                  /* over 7 in 8, because the OS is running */
	}
	return 0;
}

/* ---------- screen ---------- */
static u16 shade DATA = C_SEL;
static void next_shade(void) { shade = shade == C_SEL ? C_PANEL : C_SEL; }      /* two pale colours, so it doesn't flash */
static NOINLINE void t_fill(void) { next_shade(); fill(0, 0, 528, 320, shade); }
/* the same without SYNCO, which makes the CPU wait until each pixel has left. The OS always waits */
static NOINLINE void t_fillnw(void)
{
	u32 n = 528 * 320 / 8; u16 c;
	next_shade(); c = shade; win(0, 0, 528, 320);
	while (n--) { *LCDC = c; *LCDC = c; *LCDC = c; *LCDC = c; *LCDC = c; *LCDC = c; *LCDC = c; *LCDC = c; }
	SYNCO();
}
static void stripes(void)              /* drawn without waiting; crooked or speckled = this screen needs the waiting */
{
	int x, y;
	win(0, 0, 528, 320);
	for (y = 0; y < 320; y++) for (x = 0; x < 528; x++) *LCDC = (x >> 4) & 1 ? C_HI : C_BG;
	SYNCO();
}
static NOINLINE void t_text(void)      /* one line of 64 */
{
	static int r DATA = 1; int i; cur c; c.x = 1; c.y = r;
	for (i = 0; i < 64; i++) putc_(&c, (char)(33 + i + r), C_FG);
	r = r < 23 ? r + 1 : 1;
}

#pragma GCC push_options
#pragma GCC optimize ("Os")
/* ---------- card ---------- */
static u32 card_size DATA = 1;         /* bytes in the test file */
static u32 word_at(u32 ofs) { return ofs * 0x9e3779b1u ^ 0x42454e43u; }
static void card_write(void)
{
	u32 *b = (u32 *)BUF, i, t = 0, t0; int fd, n = 0;
	card_size = 0;
	sys_delete(tmp_path);
	if (sys_create(tmp_path, 1) < 0 || (fd = sys_open(tmp_path, 2)) < 0) { card_note = "can't write to card"; return; }
	t0 = start();
	while (card_size < TMPSZ && t < 10 * 128) {
		for (i = 0; i < BLOCK / 4; i++) b[i] = word_at(card_size + i * 4);
		n = sys_write(fd, b, BLOCK);
		t = since(t0);
		if (n != BLOCK) break;
		card_size += BLOCK;
	}
	sys_close(fd);                                                 /* the OS may finish writing here, so it counts */
	t = since(t0);
	if (n != BLOCK) { card_size = 0; card_note = "card full?"; return; }
	if (t) res[CARDWR] = rate(card_size, t, 1024);
}
static void card_read(void)
{
	u32 *b = (u32 *)BUF, i, t, t0, n = 0, ofs, seed = 1; int fd;
	if (card_size < 8 * BLOCK || (fd = sys_open(tmp_path, 1)) < 0) return;
	/* once to check it */
	for (ofs = 0; ofs < card_size; ofs += BLOCK) {
		if (sys_read(fd, b, BLOCK) != BLOCK) { card_note = "read failed"; goto out; }
		for (i = 0; i < BLOCK / 4; i++) if (b[i] != word_at(ofs + i * 4)) { card_note = "read back wrong!"; goto out; }
	}
	/* then from start to end again and again for 2 seconds, opening it anew each time */
	t0 = start();
	do {
		sys_close(fd);
		if ((fd = sys_open(tmp_path, 1)) < 0) { card_note = "read failed"; return; }
		for (ofs = 0, t = 0; ofs < card_size && t < 4 * 128; ofs += BLOCK, n += BLOCK) {
			if (sys_read(fd, b, BLOCK) != BLOCK) { card_note = "read failed"; goto out; }
			t = since(t0);
		}
	} while (t < 2 * 128 && n < 0x4000000);
	res[CARDRD] = rate(n, t, 1024);
	/* 512 bytes from places all over the file */
	t0 = start(); n = 0;
	do {
		seed = seed * 1664525u + 1013904223u;
		ofs = (seed >> 14) & (TMPSZ - 512);                    /* a multiple of 512 */
		while (ofs >= card_size) ofs >>= 1;
		ofs &= ~511u;
		if (sys_seek(fd, (int)ofs, 0) < 0 || sys_read(fd, b, 512) != 512 || b[0] != word_at(ofs)) { n = 0; break; }
		n++; t = since(t0);
	} while (t < 2 * 128 && n < 50000);
	if (n) res[CARDSM] = rate(n, t, 1);
out:
	sys_close(fd);
}

/* ---------- results file ---------- */
/* writes n bytes from BUF to a new file and checks its size */
static int put_file(const char *path, int n)
{
	int fd, k;
	sys_delete(path);
	if (sys_create(path, 1) < 0 || (fd = sys_open(path, 2)) < 0) return 0;
	k = sys_write(fd, (void *)BUF, n);
	sys_close(fd);
	if (k != n || (fd = sys_open(path, 1)) < 0) return 0;
	k = sys_get_filesize(fd);
	sys_close(fd);
	return k == n;
}
static char *add_scores(char *p, const u32 *r)
{
	int g;
	for (g = 0; g < NSCORE; g++) { u32 v = score(r, g); *p++ = ','; *p = 0; if (v != NONE) p = addnum(p, v); }
	return p;
}
static char *csv_head(char *p)
{
	static const char *const x[NX] = { "clock_set_mhz", "bus_set_mhz", "ram_mb", "frqcr_start", "frqcr_end", "pllcr", "fllfrq", "pvr", "prr" };
	int i;
	p = add(p, "bench_version,model,firmware");
	for (i = 0; i < NSCORE; i++) { *p++ = ','; p = add(p, group[i].csv); }
	for (i = 0; i < NTEST; i++) { *p++ = ','; p = add(p, test[i].csv); }
	for (i = 0; i < NX; i++) { *p++ = ','; p = add(p, x[i]); }
	return add(p, "\r\n");
}
static char *csv_line(char *p)
{
	int i;
	p = add(p, VERSION ","); p = add(p, name); *p++ = ','; p = add(p, id);
	p = add_scores(p, res);
	for (i = 0; i < NTEST; i++) { *p++ = ','; if (res[i] != NONE) p = addten(p, res[i]); }
	for (i = 0; i < NX; i++) {
		*p++ = ',';
		if (i >= X_FRQ0) { p = add(p, "0x"); p = addhex(p, ex[i]); }
		else if (ex[i]) p = i == X_RAM ? addnum(p, ex[i]) : addten(p, ex[i]);
	}
	return add(p, "\r\n");
}
/* A file from BENCH 1.0 (n bytes in BUF) has no scores: works them out from each line's results and puts them in. Returns the new length */
static int add_old_scores(int n)
{
	static const char old[] = "bench_version,model,firmware,clock_mhz,";
	char *b = (char *)BUF, *p, *q, *s, *end = b + BUFSZ; int i, lines = 0;
	for (i = 0; old[i]; i++) if (i >= n || b[i] != old[i]) return n;
	for (i = 0; i < n; i++) if (b[i] == '\n') lines++;
	if (n + 64 + lines * 40 > BUFSZ - 1024) return -1;             /* a score is at most 6 digits and a comma */
	for (p = end, i = n; i > 0; ) *--p = b[--i];                   /* to the end of BUF, to make room */
	while (*p++ != '\n') ;                                         /* its heading line is replaced */
	q = csv_head(b);
	while (p < end) {
		u32 r[NTEST]; int commas = 0;
		while (p < end && *p != '\n' && (*p != ',' || ++commas < 3)) *q++ = *p++;
		if (commas == 3) {
			for (s = p, i = 0; i < NTEST; i++) {                   /* s is at a comma or at the end of the line */
				u32 v = 0; int digits = 0;
				if (s < end && *s == ',') s++;
				for (; s < end && *s >= '0' && *s <= '9'; s++, digits++) v = (v << 3) + (v << 1) + (u32)(*s - '0');
				v = (v << 3) + (v << 1);
				if (s < end && *s == '.') { s++; if (s < end && *s >= '0' && *s <= '9') v += (u32)(*s++ - '0'); }
				r[i] = digits ? v : NONE;
				while (s < end && *s != ',' && *s != '\n') s++;
			}
			q = add_scores(q, r);
		}
		while (p < end && (*q++ = *p++) != '\n') ;
	}
	return (int)(q - b);
}
/* Adds our line to BENCH.CSV. The whole file goes through BUF; the .BAK copy is there in case the power goes in between */
static const char *save(void)
{
	char *b = (char *)BUF; int fd, n = 0, sz;
	fd = sys_open(csv_path, 1);
	if (fd >= 0) {
		sz = sys_get_filesize(fd);
		if (sz > BUFSZ - 1024) { sys_close(fd); return "Not saved: BENCH.CSV is full. Move it off the card."; }
		n = sz > 0 ? sys_read(fd, b, sz) : 0;
		sys_close(fd);
		if (sz < 0 || n != sz) return "Not saved: couldn't read the old BENCH.CSV.";
		if (n && b[n - 1] != '\n') { b[n++] = '\r'; b[n++] = '\n'; }
		n = add_old_scores(n);
		if (n < 0) return "Not saved: BENCH.CSV is full. Move it off the card.";
	}
	if (!n) n = csv_head(b) - b;
	n = csv_line(b + n) - b;
	if (!put_file(bak_path, n)) { sys_delete(bak_path); return "Not saved: couldn't write to the card."; }
	if (!put_file(csv_path, n)) return "Couldn't write BENCH.CSV. The results are in BENCH.BAK.";
	sys_delete(bak_path);
	return 0;
}

/* ---------- main ---------- */
/* until any key changes, or 5 minutes. The key codes of most models aren't known */
static void any_key(void)
{
	u16 idle[6]; int i, t = 0; u8 last; u32 spin = 0;
	pause_(64);
	for (i = 0; i < 6; i++) idle[i] = KEYSC[i];
	for (last = *RSEC; t < 300 && spin < 0x20000000; spin++) {
		if (*RSEC != last) { last = *RSEC; if (++t == 50) os_wake(); }
		for (i = 0; i < 6; i++) if (KEYSC[i] != idle[i]) { os_wake(); pause_(32); return; }
	}
}
static void registers(void)
{
	u32 f = W(0xa4150000), m;
	ex[X_FRQ0] = f; ex[X_PLL] = W(0xa4150024); ex[X_FLL] = W(0xa4150050); ex[X_PVR] = W(0xff000030); ex[X_PRR] = W(0xff000044);
	if ((ex[X_PLL] & 0x5000) != 0x5000) return;                    /* not made from the 32768 Hz crystal by both multipliers */
	m = (ex[X_FLL] & 0x7ff) << 15;
	if (ex[X_FLL] & 0x4000) m >>= 1;
	m = muldiv(m, ((f >> 24) & 63) + 1, 1);
	ex[X_SET] = muldiv(m >> (((f >> 20) & 15) + 1), 1, 100000);    /* to 0.1 MHz */
	ex[X_BUS] = muldiv(m >> (((f >> 8) & 15) + 1), 1, 100000);
}

int __attribute__((section(".text.entry"))) entry(u32 *os_arg, u32 dispatcher)
{
	static const struct { void (*f)(void); u32 units, per; u16 ticks; } job[] = {
		{ t_clock, 100000, 1000000, 256 }, { t_sieve, 1, 1, 128 }, { t_crc, 1024, 1024, 128 }, { t_maths, 100, 1000, 128 },
		{ t_copy, 4096, 1048576, 128 }, { t_ramrd, BIG, 1048576, 128 }, { t_ramwr, BUFSZ, 1048576, 128 }, { t_flash, BIG, 1048576, 128 },
		{ t_fill, 1, 1, 256 }, { t_fillnw, 1, 1, 256 }, { t_text, 64, 1, 128 }
	};
	static const char magic[] = "CASIODICS04R"; const char *err; int i, known = 1;
	(void)os_arg; (void)dispatcher;
	os_wake();
	for (i = 0; i < NTEST; i++) res[i] = NONE;
	for (i = 0; i < NX; i++) ex[i] = 0;
	for (i = 0; i < 12; i++) if (ROM_ID[i] != magic[i]) known = 0;
	name = "unknown model";
	if (known) {
		for (i = 0; i < 4; i++) { char c = ROM_ID[12 + i]; id[i] = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ? c : '?'; }
		for (i = 0; i < NMODEL; i++) {
			const char *c = model[i].code;
			if (c[0] == id[0] && c[1] == id[1] && c[2] == id[2] && c[3] == id[3]) name = model[i].name;
		}
		registers();
		ex[X_RAM] = ram_size();
	}
	draw_all(0);
	row(22, "Checking the clock...", C_FG);
	if (!clock_ok()) {
		row(22, "The clock chip doesn't tick as expected, so nothing can be timed", C_ERR);
		row(23, "Press any key to leave.", C_HI);
		any_key(); return -2;
	}
	row(22, "Takes about half a minute. Please don't press any keys.", C_FG);
	for (i = 0; i <= TEXT; i++) {
		if (!known && (i == RAMRD || i == FLASH)) { draw_test(i, 0); continue; }       /* other hardware: leave its memory alone */
		if (i < FILL) draw_test(i, 1);
		if (i == TEXT) fill(0, 0, 528, 320, C_BG);
		res[i] = measure(job[i].f, job[i].units, job[i].per, job[i].ticks);
		if (i == FILLNW) { stripes(); pause_(192); }
		if (i < FILL) draw_test(i, 0);
	}
	os_wake();
	draw_all(CARDWR);
	row(22, "Testing the card. Don't take it out.", C_FG);
	draw_test(CARDWR, 1); card_write(); draw_test(CARDWR, 0);
	draw_test(CARDRD, 1); card_read(); draw_test(CARDWR, 0); draw_test(CARDRD, 0); draw_test(CARDSM, 0);
	sys_delete(tmp_path);
	draw_score(G_CARD); draw_big();
	if (known) ex[X_FRQ1] = W(0xa4150000);
	if (ex[X_FRQ0] != ex[X_FRQ1]) row(21, "The OS changed the CPU speed during the test: run it again.", C_ERR);
	err = save();
	row(22, err ? err : "Saved as a new line in BENCH.CSV on the card.", err ? C_ERR : C_OK);
	row(23, "Press any key to leave.", C_HI);
	any_key();
	return -2;
}
