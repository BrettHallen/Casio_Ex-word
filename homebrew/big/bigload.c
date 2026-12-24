/*
 * BIGLOAD - starts a program too big for the 30 KB window. Built once per program: NAME.BIN loads \HOMEBREW\NAME.BIG.
 * An SDBOOT program for the Homebrew Launcher. It reads the card and writes RAM, nothing else.
 *
 * Order: right model? file there, right header, does it fit? load it with a progress bar, check the CRC-32, zero .bss, write
 * the CPU's data cache back and drop old instruction cache lines, run it on its own stack, check that the stack was enough.
 * No .bss here: everything static has an initial value.
 */
#include "lcd.h"
#include "../sdload/oswake.h"
#include "big.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
int run_big(int (*entry)(const struct big_env *), const struct big_env *env, char *stack_end);
void big_exit(int);

#define PATH   "\\\\crd0\\HOMEBREW\\" NAME ".BIG"
#define MODEL  (*(volatile u32 *)0x8001ff8c)       /* ROM header; "C468" on the XD-N4800 */
#define CHUNK  0x4000
#define GUARD  0x5afe57acu                          /* fills the last 256 bytes of the stack */
#define HDR    ((const struct big_hdr *)BIG_BASE)

static void text(int row, const char *s, u16 col) { cur c; c.x = 0; c.y = row; puts_(&c, s, col); }
static void number(int row, const char *s, u32 v) { cur c; c.x = 0; c.y = row; puts_(&c, s, C_FG); hex(&c, v); }
static int fail(const char *a, const char *b)
{
	text(5, a, C_ERR); text(6, b, C_FG);
	text(8, "KETTEI = back to the launcher", C_HI);
	os_wake();
	wait_key(120);
	return -2;
}
static u32 crc32(const u8 *p, u32 n)
{
	static const u32 t[16] = { 0, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
		0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c };
	u32 c = 0xffffffff;
	while (n--) { c ^= *p++; c = c >> 4 ^ t[c & 15]; c = c >> 4 ^ t[c & 15]; }
	return ~c;
}
/* 0 if the first `got` bytes hold a header that fits a file of `size` bytes */
static const char *bad_header(int got, u32 size)
{
	const char *m = BIG_MAGIC; int i;
	if (got < 64) return "It could not be read.";
	for (i = 0; i < 16; i++) if (HDR->magic[i] != (i < 10 ? m[i] : 0)) return "It is not a big program (no EXWBIGAPP1 at the start).";
	if (HDR->file != size) return "It is not complete. Copy it to the card again.";
	if (HDR->base != BIG_BASE || HDR->end < BIG_BASE + size || HDR->end > BIG_END || (HDR->end & 31) || (HDR->stack & 31) ||
	    HDR->stack < 0x1000 || HDR->stack > BIG_END - HDR->end || (HDR->entry & 1) || HDR->entry < BIG_BASE + 64 ||
	    HDR->entry >= BIG_BASE + size) return "Its header asks for memory it cannot have.";
	return 0;
}

int __attribute__((section(".text.entry"))) entry(u32 *os_arg, u32 dispatcher)
{
	struct big_env env; const char *why; u32 size, done = 0, *g; int fd, got, r, i, secs = 0; u8 last = *RSEC;
	os_wake();
	fill(0, 0, 528, 320, C_BG);
	text(0, "LOADING " NAME, C_TITLE);
	if (MODEL != 0x43343638) return fail("Big programs only run on the XD-N4800 so far.", "Nothing was loaded.");
	if ((u32)&env >= BIG_BASE && (u32)&env < BIG_END) return fail("The OS keeps its stack in this memory.", "Nothing was loaded.");
	fd = sys_open(PATH, 1);
	if (fd < 0) return fail(NAME ".BIG is not in the HOMEBREW folder.", "Copy it there, next to " NAME ".BIN.");
	size = (u32)sys_get_filesize(fd);
	if (size < 128 || size > BIG_END - BIG_BASE) { sys_close(fd); return fail(NAME ".BIG has the wrong size.", "Copy it to the card again."); }
	fill(4, 28, 520, 1, C_DIM); fill(4, 41, 520, 1, C_DIM);
	while (done < size) {
		int want = size - done > CHUNK ? CHUNK : (int)(size - done);
		got = sys_read(fd, (void *)(BIG_BASE + done), want);
		if (!done && (why = bad_header(got, size))) { sys_close(fd); return fail(NAME ".BIG can't be used.", why); }
		if (got != want) { sys_close(fd); return fail("The card stopped reading.", "Take the card out, put it back and try again."); }
		done += (u32)got;
		fill(4, 30, (u16)(520 * (done >> 8) / ((size + 255) >> 8)), 10, C_HI);
		if (*RSEC != last) { last = *RSEC; secs++; }
	}
	sys_close(fd);
	if (crc32((const u8 *)BIG_BASE + 64, size - 64) != HDR->crc) return fail(NAME ".BIG is damaged (checksum).", "Copy it to the card again.");

	for (g = (u32 *)(BIG_BASE + size); g < (u32 *)HDR->end; g++) *g = 0;
	env.os_arg = os_arg; env.dispatcher = dispatcher;
	env.heap = (char *)HDR->end; env.stack_end = (char *)BIG_END; env.stack = env.heap_end = env.stack_end - HDR->stack;
	env.exit = big_exit; env.path = PATH; env.load_secs = secs;
	for (g = (u32 *)env.stack, i = 0; i < 64; i++) g[i] = GUARD;
	{
		register u32 a __asm__("r1");
		for (a = BIG_BASE; a < BIG_BASE + size; a += 32) __asm__ volatile (".word 0x01b3" : : "r"(a) : "memory");  /* ocbwb @r1 */
		SYNCO();
		for (a = BIG_BASE; a < BIG_BASE + size; a += 32) __asm__ volatile (".word 0x01e3" : : "r"(a) : "memory");  /* icbi @r1 */
		SYNCO();
	}
	r = run_big((int (*)(const struct big_env *))HDR->entry, &env, env.stack_end);

	for (i = 0; i < 64; i++) if (((u32 *)env.stack)[i] != GUARD) {
		fill(0, 0, 528, 320, C_BG);
		text(0, NAME " HAS ENDED", C_TITLE);
		number(2, "Return code ", (u32)r);
		return fail("It used more stack than it asked for.", "Raise the stack size in its build script.");
	}
	return -2;
}
