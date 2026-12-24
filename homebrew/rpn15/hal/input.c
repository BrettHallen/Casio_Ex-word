/* input.c - the EX-word's clock, keyboard and touch pad. The pad, the small screen above the keyboard, has 4 rows of 10 keys: just what a 15C has */
#include "ex.h"
#include "../../sdload/oswake.h"
#include "../../sdload/subscr.h"
#include "../../keymap/keymap.h"

/* ---------- clock ---------- */
#define R64CNT ((volatile u8 *)0xa413fec0)      /* 1/128 seconds, 7 bits */
#define RMIN   ((volatile u8 *)0xa413fec4)
#define RHOUR  ((volatile u8 *)0xa413fec6)
#define DAY    (86400u * 128)
static u32 bcd(u32 v) { return (v >> 4 & 15) * 10 + (v & 15); }
u32 ex_now(void)
{
	static u32 last, days;
	u32 s, m, h, c, t;
	do { s = *RSEC; m = *RMIN; h = *RHOUR; c = *R64CNT & 127; } while (s != *RSEC || c > (*R64CNT & 127));
	t = ((bcd(h & 0x3f) * 60 + bcd(m & 0x7f)) * 60 + bcd(s & 0x7f)) * 128 + c;
	if (t + DAY / 2 < last) days++;                 /* midnight */
	last = t;
	return t + days * DAY;
}

/* ---------- keys ---------- */
static u8 map[KM_SIZE];
static u16 old[6], stuck[6];                    /* stuck: bits that were set at the start; ignored until they read 0 */
static bool shift, shift_used;                  /* shift: tapped or held */
static int held = -1; static u32 repeat_at;     /* the key that repeats, and when next */
static int queue[32]; static unsigned q_in, q_out;

static void put(int k) { if (q_in - q_out < 32) queue[q_in++ % 32] = k; }
bool in_shift(void) { return shift; }
static bool repeats(int k) { return k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDN || k == K_DEL; }

static void scan_keys(u32 t)
{
	u16 now[6]; int w, b, k; bool hit = false;
	for (w = 0; w < 6; w++) { now[w] = KEYSC[w]; stuck[w] &= now[w]; now[w] &= (u16)~stuck[w]; }
	/* SHIFT first, so that it counts for a key found in the same look */
	if (map[K_SHIFT] < KM_TOUCH) {
		w = map[K_SHIFT] >> 4; b = 1 << (map[K_SHIFT] & 15);
		if (now[w] & b && !(old[w] & b)) { shift = !shift; shift_used = false; hit = true; }
		if (!(now[w] & b) && old[w] & b && shift_used) shift = false;
	}
	for (w = 0; w < 6; w++) {
		u16 fresh = now[w] & (u16)~old[w];
		old[w] = now[w];
		for (b = 0; b < 16; b++) if (fresh >> b & 1) {
			k = keymap_fold(keymap_find(map, w * 16 + b));
			hit = true;
			if (k < 0 || k == K_SHIFT) continue;
			put(shift ? k + EV_SHIFT : k);
			held = repeats(k) && !shift ? w * 16 + b : -1;
			repeat_at = t + 64;
			if (map[K_SHIFT] < KM_TOUCH && now[map[K_SHIFT] >> 4] >> (map[K_SHIFT] & 15) & 1) shift_used = true;
			else shift = false;                     /* tapped SHIFT is for one key */
		}
	}
	if (held >= 0) {
		if (!(now[held >> 4] >> (held & 15) & 1)) held = -1;
		else if ((int)(t - repeat_at) >= 0) { if (q_in == q_out) put(keymap_fold(keymap_find(map, held))); repeat_at = t + 10; hit = true; }
	}
	if (hit) os_wake();
}

/* ---------- touch pad ---------- */
static subscr sub; static bool pad;
static int page = PAD_NONE, pad_down = -1;      /* the cell under the pen, or -1 */
/* the keys again, in at most two lines of four characters */
static const char *const caps[3][40] = {
	{ "\xfbx", "e\7", "10\7", "y\7", "1/x", "CHS", "7", "8", "9", "\xf6",  "SST", "GTO", "SIN", "COS", "TAN", "EEX", "4", "5", "6", "\5",
	  "R/S", "GSB", "R\x19", "x\6y", "\x1b", "ENT\nER", "1", "2", "3", "-",  "ME\nNU", "f", "g", "STO", "RCL", "ENT\nER", "0", ".", "\xe4+", "+" },
	{ "A", "B", "C", "D", "E", "MAT\nRIX", "FIX", "SCI", "ENG", "SOL\nVE",  "LBL", "HYP", "DIM", "(i)", "I", "RES\nULT", "x\6", "DSE", "ISG", "\13",
	  "PSE", "CLR\n\xe4", "CLR\nPRG", "CLR\nREG", "PRE\nFIX", "RAN\n#", "\x1aR", "\x1aH\nMS", "\x1aR\nAD", "Re\6\nIm",  "ME\nNU", "f", "g", "FRA\nC", "USE\nR", "RAN\n#", "x!", "\3,r", "LR", "P\ny,x" },
	{ "x\xfd", "LN", "LOG", "%", "\10%", "ABS", "DEG", "RAD", "GRD", "x\xf3y",  "BST", "HYP\n\4", "SIN\n\4", "COS\n\4", "TAN\n\4", "\xe3", "SF", "CF", "F?", "x=0",
	  "P/R", "RTN", "R\x18", "RND", "CLx", "LST\nx", "\x1aP", "\x1aH", "\x1a" "D\nEG", "TES\nT",  "ME\nNU", "f", "g", "INT", "MEM", "LST\nx", "\2", "s", "\xe4-", "C\ny,x" },
};
static void pad_cell(int i, bool down)
{
	const char *s = page == PAD_MENU ? "" : caps[page][i], *l[2] = { s, "" }; int len[2] = { 0, 0 }, r, x, n = 0; u16 row[24], fg, bg;
	bool wide = page == PAD_MENU;                   /* four big keys */
	static const char *const menu[4] = { "\x18", "\x19", "ENTER", "BACK" };
	int w = wide ? 60 : 24, h = wide ? 96 : 24, x0 = i % (wide ? 4 : 10) * w, y0 = wide ? 0 : i / 10 * 24, lines;
	static u16 line[60];
	if (wide) { l[0] = menu[i]; }
	for (n = 0; l[0][n] && l[0][n] != '\n'; n++) ;
	len[0] = n;
	if (l[0][n]) { l[1] = l[0] + n + 1; while (l[1][len[1]]) len[1]++; }
	lines = len[1] ? 2 : 1;
	fg = page == PAD_F && i != 30 && i != 32 ? 0x9a00 : page == PAD_G && i != 30 && i != 31 ? C_HI : C_FG;
	bg = i == 31 && !wide ? 0xfe8c : i == 32 && !wide ? 0xaedf : C_BG;
	if (down) { u16 t = fg; fg = C_BG; bg = t; }
	(void)row;
	for (r = 0; r < h; r++) {
		for (x = 0; x < w; x++) line[x] = r == h - 1 || x == w - 1 ? C_DIM : bg;
		for (n = 0; n < lines; n++) {
			int top = (h - 1 - lines * 11) / 2 + n * 11, left = (w - len[n] * 6) / 2, c, b;
			if (r < top || r >= top + 12) continue;
			for (c = 0; c < len[n]; c++) for (b = 0; b < 6; b++) if (glyph((u8)l[n][c])[r - top] >> (7 - b) & 1 && left + c * 6 + b < w - 1) line[left + c * 6 + b] = fg;
		}
		ss_line(x0, y0 + r, w, line);
	}
}
void pad_show(int p)
{
	int i;
	if (p == page || !pad) return;
	page = p;
	if (page == PAD_NONE) return;
	for (i = 0; i < (page == PAD_MENU ? 4 : 40); i++) pad_cell(i, false);
	if (pad_down >= 0) pad_down = 99;               /* the pen is still down from the other page */
}
static void scan_pad(void)
{
	int x, y; static u8 up;
	if (!pad || page == PAD_NONE) return;
	if (!ss_touch(&sub, &x, &y)) {
		if (pad_down >= 0 && ++up > 1) { if (pad_down < 40) pad_cell(pad_down, false); pad_down = -1; }
		return;
	}
	up = 0;
	if (pad_down >= 0) return;                      /* one key per touch */
	pad_down = page == PAD_MENU ? x / 60 : y / 24 * 10 + x / 24;
	pad_cell(pad_down, true);
	if (page == PAD_MENU) { static const u8 k[4] = { K_UP, K_DOWN, K_ENTER, K_BACK }; put(k[pad_down]); }
	else put(EV_PAD + pad_down);
	os_wake();
}
int in_event(void)                                      /* looks at the keys 64 times a second, at the pad 32 times */
{
	static u32 last; static u8 n; u32 t;
	static u8 tick; u8 c = *R64CNT;                 /* be quick about "nothing": a running program asks often */
	if (c != tick) {
		tick = c;
		t = ex_now();
		if (t - last >= 2) { last = t; scan_keys(t); if (++n & 1) scan_pad(); }
	}
	return q_in != q_out ? queue[q_out++ % 32] : -1;
}

/* ---------- start and end ---------- */
bool in_open(void)
{
	int i; cur c = { 1, 1 };
	os_wake();
	if (!keymap_load(KM_FILE, map) || map[K_ENTER] == KM_NONE) {
		fill(0, 0, 528, 320, C_BG);
		puts_(&c, "RPN15 needs the key map.", C_ERR); c.x = 1; c.y = 3;
		puts_(&c, "Run KEYMAP from the launcher first. Once per card is enough.", C_FG); c.x = 1; c.y = 5;
		puts_(&c, "KETTEI = back to the launcher", C_HI);
		wait_key(120);
		return false;
	}
	for (i = 0; i < 6; i++) { stuck[i] = KEYSC[i]; old[i] = 0; }
	pad = ss_open(&sub);
	return true;
}
void in_close(void)
{
	if (pad) ss_close(&sub);
	wait_release();
	os_wake();
}
