/*
 * HBL - Homebrew Launcher (XD-A4800). An SDBOOT.BIN: copy it to the card root as SDBOOT.BIN and open 類語例解辞典.
 * Lists the SDBOOT-format programs in \\crd0\HOMEBREW\*.BIN and runs the chosen one.
 * Controls: cursor up/down = move, page up/down = jump a page, a letter = first program starting with it, 訳/決定 = run.
 * Last item = back to the menu. Letters need \\crd0\HOMEBREW\KEYMAP.DAT (made by KEYMAP.BIN); the other keys don't.
 * Key bits (from KEYVIEW, KEYSC u16 words at 0xA44B0000): up W3 B14, down W3 B7, left W3 B15, right W4 B7,
 * page up W1 B15, page down W2 B7, 訳/決定 W3 B6. A key counts as pressed when its bit reads 1. Bits that
 * already read 1 when the launcher starts are ignored until they read 0 once (a program can leave KEYSC stale).
 * The start and each keypress call the OS activity hook (undim + restart the 60 s dim timer), see ../sdload/oswake.h.
 * The chosen program is loaded over the launcher at 0x74000800 by a small stub that lives on the OS stack, then
 * called as int entry(u32 *os_arg, u32 dispatcher) (0x74000810). When it returns, the stub reloads
 * \\crd0\SDBOOT.BIN (this launcher) and you are back in the list. Program limit 0x7800 bytes. Read-only on internal storage, nothing is written.
 */
#include "lcd.h"
#define DATA __attribute__((section(".data")))
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
int sys_findfirst(const char *, int *, char *, u32 *); int sys_findnext(int, char *, u32 *); int sys_findclose(int);
#include "../keymap/keymap.h"

#define DIR       "\\\\crd0\\HOMEBREW"
#define NAMES     ((char *)0x74006000)   /* 64 x 32 bytes scratch (image must stay below) */
#define MAXN      64
#define STUB_OFF  0x400                  /* run stub goes this far below the saved OS frame (on the OS stack) */
#define PROG_MAX  0x7800u
#define ROWS      16                     /* visible list rows (screen rows below y=296 aren't visible) */
#define TOP       4                      /* first list row on screen */

extern char stub_start[], stub_end[];

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static char *scpy(char *d, const char *s) { while ((*d = *s++)) d++; return d; }
static int is_bin(const char *n)
{
	int l = slen(n);
	return l > 4 && n[l - 4] == '.' && (n[l - 3] | 0x20) == 'b' && (n[l - 2] | 0x20) == 'i' && (n[l - 1] | 0x20) == 'n';
}
/* skip macOS junk the Finder writes on the card: AppleDouble forks "._NAME.BIN" and any dot/underscore name */
static int is_junk(const char *n) { return n[0] == '.' || n[0] == '_'; }
static int scmpi(const char *a, const char *b)
{
	for (;; a++, b++) {
		int x = (*a >= 'a' && *a <= 'z') ? *a - 32 : *a, y = (*b >= 'a' && *b <= 'z') ? *b - 32 : *b;
		if (x != y || !x) return x - y;
	}
}

static void text(int row, const char *s, u16 col) { cur c; c.x = 0; c.y = row; puts_(&c, s, col); }
static void clear_row(int row) { fill(0, 4 + row * 12, 528, 12, C_BG); }

/* scroll hint next to the list: a small triangle and "N more above/below"; blank if nothing is hidden on that side.
 * Counts programs; with only the last item hidden it says so. */
static void hint(int row, int up, int hidden, int programs)
{
	cur c; int i;
	clear_row(row);
	if (hidden <= 0) return;
	for (i = 0; i < 4; i++) fill(12 + (up ? 3 - i : i), 8 + row * 12 + i, up ? 2 + i * 2 : 8 - i * 2, 1, C_HI);
	c.x = 3; c.y = row;
	if (programs <= 0) { puts_(&c, "Back to menu below", C_HI); return; }
	if (programs > 9) putc_(&c, '0' + programs / 10, C_HI);
	putc_(&c, '0' + programs % 10, C_HI);
	puts_(&c, up ? " more above" : " more below", C_HI);
}

static void draw(int n, int sel, int first)
{
	int i, r;
	hint(TOP - 1, 1, first, first);
	hint(TOP + ROWS, 0, n + 1 - first - ROWS, n - first - ROWS);
	for (r = 0; r < ROWS; r++) {
		i = first + r;
		clear_row(TOP + r);
		if (i > n) continue;
		{
			cur c; c.x = 1; c.y = TOP + r;
			puts_(&c, i == sel ? "> " : "  ", C_HI);
			if (i == n) puts_(&c, "[ Back to menu ]", i == sel ? C_HI : C_DIM);
			else puts_(&c, NAMES + i * 32, i == sel ? C_HI : C_FG);
		}
	}
}

/* the first program whose name starts with letter l (0-25), or -1 */
static int find_letter(int n, int l)
{
	int i;
	for (i = 0; i < n; i++) if ((NAMES[i * 32] & 0xdf) == 'A' + l) return i;
	return -1;
}

static void message(const char *a, const char *b, u16 col)
{
	clear_row(TOP + ROWS + 1); clear_row(TOP + ROWS + 2);
	text(TOP + ROWS + 1, a, col);
	if (b) text(TOP + ROWS + 2, b, C_FG);
}

enum { N_NONE, N_UP, N_DOWN, N_PGUP, N_PGDN, N_OK, N_LETTER };     /* N_LETTER + 0-25 = A-Z */
static const unsigned char kw[] = { 0, 3, 3, 1, 2, 3 }, kb[] = { 0, 14, 7, 15, 7, 6 };

static u16 ign[6] DATA = { 0 };            /* bits ignored until they read 0 once */
static u8 keymap[KM_SIZE] DATA = { 0 };     /* only the letters are used, see ../keymap/keymap.h */
static int down(int k)
{
	int w, b; u16 v, m;
	if (k >= N_LETTER) { w = keymap[K_A + k - N_LETTER]; b = w & 15; w >>= 4; if (w > 5) return 0; }     /* not mapped */
	else { w = kw[k]; b = kb[k]; }
	v = KEYSC[w]; m = (u16)(1 << b);
	ign[w] &= v;
	return (v & m) && !(ign[w] & m);
}

#include "../sdload/oswake.h"

/* waits for a new key press (N_*, N_LETTER + 0-25) or `secs` seconds of no input (N_NONE).
 * Holding a key repeats, except 訳/決定. 訳/決定 is reported after it is released. */
static int get_key(int secs)
{
	static int rep DATA = 0;
	int s = 0, k; u8 last = *RSEC; u32 i;
	for (;;) {
		for (k = N_UP; k < N_LETTER + 26; k++)
			if (down(k)) break;
		if (k < N_LETTER + 26) break;
		rep = 0;
		if (*RSEC != last) { last = *RSEC; if (++s >= secs) return N_NONE; }
	}
	if (!rep) os_wake();
	if (k == N_OK) { while (down(N_OK)) ; for (i = 0; i < 0x80000; i++) ; return N_OK; }
	/* first press: wait a bit; held: repeat faster */
	for (i = 0; i < (rep ? 0x60000u : 0x300000u); i++)
		if (!down(k)) { rep = 0; for (i = 0; i < 0x40000; i++) ; return k; }
	rep = 1;
	return k;
}

/* checks the file, returns an open fd (positioned at 0) and size, or <0 with a message shown */
static int prepare(const char *name, int *size)
{
	char path[64]; unsigned char h[16]; int fd, sz, got;
	scpy(scpy(scpy(path, DIR), "\\"), name);
	fd = sys_open(path, 1);
	if (fd < 0) { message("Can't open file.", name, C_ERR); return -1; }
	sz = sys_get_filesize(fd);
	got = sys_read(fd, h, 16);
	sys_close(fd);
	if (sz < 0x14 || sz > (int)PROG_MAX) { message("Bad size (max 0x7800 bytes).", name, C_ERR); return -1; }
	if (got != 16 || h[0] != 'E' || h[1] != 'X' || h[2] != 'W' || h[3] != 'S' || h[4] != 'D' || h[5] != 'B' ||
	    h[6] != 'O' || h[7] != 'O' || h[8] != 'T' || h[9] != '1') { message("Not an SDBOOT program (EXWSDBOOT1).", name, C_ERR); return -1; }
	fd = sys_open(path, 1);
	if (fd < 0) { message("Can't reopen file.", name, C_ERR); return -1; }
	*size = sz;
	return fd;
}

int hbl_main(u32 *os_arg, u32 dispatcher, u32 *save)
{
	char name[96]; u32 attr; int h = -1, n = 0, i, j, sel = 0, first = 0, in;
	(void)dispatcher;
	os_wake();                              /* a program may have come back with the screen dimmed */
	fill(0, 0, 528, 320, C_BG);
	text(0, "BRETT'S HOMEBREW LAUNCHER", C_TITLE);
	text(1, "Programs in \\\\crd0\\HOMEBREW\\*.BIN", C_DIM);
	if (keymap_load(KM_FILE, keymap)) text(TOP + ROWS + 3, "Up/Down: choose  Page, A-Z: jump  YAKU/KETTEI: run", C_DIM);
	else {
		for (i = 0; i < KM_SIZE; i++) keymap[i] = KM_NONE;     /* not a key map: don't use what was read */
		text(TOP + ROWS + 3, "Up/Down: choose  Page: jump  YAKU/KETTEI: run", C_DIM);
		text(2, "Run KEYMAP once to jump to programs by letter", C_DIM);
	}

	if (sys_findfirst(DIR "\\*.*", &h, name, &attr) == 0) {
		do {
			if (!(attr & 0x10) && is_bin(name) && !is_junk(name) && n < MAXN && slen(name) < 31) { scpy(NAMES + n * 32, name); n++; }
		} while (sys_findnext(h, name, &attr) == 0);
		sys_findclose(h);
	}
	/* sort names (insertion sort) */
	for (i = 1; i < n; i++)
		for (j = i; j > 0 && scmpi(NAMES + (j - 1) * 32, NAMES + j * 32) > 0; j--) {
			char t[32]; scpy(t, NAMES + j * 32); scpy(NAMES + j * 32, NAMES + (j - 1) * 32); scpy(NAMES + (j - 1) * 32, t);
		}
	if (n == 0) message("No programs found.", "Put programs (*.BIN) in a HOMEBREW folder on the card.", C_ERR);

	wait_release();                         /* the press that opened the dictionary */
	{ for (i = 0; i < 6; i++) ign[i] = KEYSC[i];
	draw(n, sel, first);
	for (;;) {
		in = get_key(180);
		if (in == N_NONE) return -2;         /* idle 3 minutes: back to menu */
		if (in != N_OK) {
			if (in >= N_LETTER) {
				i = find_letter(n, in - N_LETTER);
				if (i < 0 || i == sel) continue;
				sel = i;
			}
			else if (in == N_UP) sel = sel > 0 ? sel - 1 : n;
			else if (in == N_DOWN) sel = sel < n ? sel + 1 : 0;
			else if (in == N_PGUP) sel = sel > ROWS ? sel - ROWS : 0;
			else if (in == N_PGDN) sel = sel + ROWS < n ? sel + ROWS : n;
			if (sel < first) first = sel;
			if (sel >= first + ROWS) first = sel - ROWS + 1;
			message("", 0, 0);
			draw(n, sel, first);
			continue;
		}
		if (sel == n) return -2;
		{
			int size, fd = prepare(NAMES + sel * 32, &size);
			if (fd < 0) continue;
			message("Loading...", NAMES + sel * 32, C_OK);
			/* place the stub above the load area, flush it, and jump (never returns here) */
			{
				u32 sa = ((u32)save - STUB_OFF) & ~31u;
				char *d = (char *)sa, *s = stub_start;
				register u32 a __asm__("r1");
				while (s < stub_end) *d++ = *s++;
				for (a = sa; a < sa + (u32)(stub_end - stub_start) + 32; a += 32)
					__asm__ volatile (".word 0x01b3\n\t.word 0x01e3" : : "r"(a) : "memory");
				SYNCO();
				((void (*)(int, int, u32 *, u32 *))sa)(fd, size, os_arg, save);
			}
		}
	}
}
}
