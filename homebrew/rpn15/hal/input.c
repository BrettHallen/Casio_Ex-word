/* input.c - the EX-word's clock, keyboard, touch pad and main touch screen. The pad, the small screen above the keyboard, has 4 rows of 10 keys: just what a 15C or a 16C has */
#include "ex.h"
#include <string.h>
#include "../../sdload/oswake.h"
#include "../../sdload/subscr.h"
#include "../../sdload/maintouch.h"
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

static void touched(int k)                      /* a key from the pad or the screen uses up a tapped SHIFT, like any other */
{
	put(k);
	if (map[K_SHIFT] >= KM_TOUCH || !(old[map[K_SHIFT] >> 4] >> (map[K_SHIFT] & 15) & 1)) shift = false; else shift_used = true;
	os_wake();
}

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
static const char *const caps[2][3][40] = { {
	{ "\xfbx", "e\7", "10\7", "y\7", "1/x", "CHS", "7", "8", "9", "\xf6",  "SST", "GTO", "SIN", "COS", "TAN", "EEX", "4", "5", "6", "\5",
	  "R/S", "GSB", "R\x19", "x\6y", "\x1b", "ENT\nER", "1", "2", "3", "-",  "ME\nNU", "f", "g", "STO", "RCL", "ENT\nER", "0", ".", "\xe4+", "+" },
	{ "A", "B", "C", "D", "E", "MAT\nRIX", "FIX", "SCI", "ENG", "SOL\nVE",  "LBL", "HYP", "DIM", "(i)", "I", "RES\nULT", "x\6", "DSE", "ISG", "\13",
	  "PSE", "CLR\n\xe4", "CLR\nPRG", "CLR\nREG", "PRE\nFIX", "RAN\n#", "\x1aR", "\x1aH\nMS", "\x1aR\nAD", "Re\6\nIm",  "ME\nNU", "f", "g", "FRA\nC", "USE\nR", "RAN\n#", "x!", "\3,r", "LR", "P\ny,x" },
	{ "x\xfd", "LN", "LOG", "%", "\10%", "ABS", "DEG", "RAD", "GRD", "x\xf3y",  "BST", "HYP\n\4", "SIN\n\4", "COS\n\4", "TAN\n\4", "\xe3", "SF", "CF", "F?", "x=0",
	  "P/R", "RTN", "R\x18", "RND", "CLx", "LST\nx", "\x1aP", "\x1aH", "\x1a" "D\nEG", "TES\nT",  "ME\nNU", "f", "g", "INT", "MEM", "LST\nx", "\2", "s", "\xe4-", "C\ny,x" },
}, {
	{ "A", "B", "C", "D", "E", "F", "7", "8", "9", "\xf6",  "GSB", "GTO", "HEX", "DEC", "OCT", "BIN", "4", "5", "6", "\5",
	  "R/S", "SST", "R\x19", "x\6y", "\x1b", "ENT\nER", "1", "2", "3", "-",  "ME\nNU", "f", "g", "STO", "RCL", "ENT\nER", "0", ".", "CHS", "+" },
	{ "SL", "SR", "RL", "RR", "RLn", "RRn", "MAS\nKL", "MAS\nKR", "RMD", "XOR",  "x\6\n(i)", "x\6I", "SH\nHEX", "SH\nDEC", "SH\nOCT", "SH\nBIN", "SB", "CB", "B?", "AND",
	  "(i)", "I", "CLR\nPRG", "CLR\nREG", "PRE\nFIX", "WIN\nDOW", "1's", "2's", "UN\nSGN", "NOT",  "ME\nNU", "f", "g", "WSI\nZE", "FLO\nAT", "WIN\nDOW", "MEM", "STA\nTUS", "EEX", "OR" },
	{ "LJ", "ASR", "RLC", "RRC", "RLC\nn", "RRC\nn", "#B", "ABS", "DBL\nR", "DBL\n\xf6",  "RTN", "LBL", "DSZ", "ISZ", "\xfbx", "1/x", "SF", "CF", "F?", "DBL\n\5",
	  "P/R", "BST", "R\x18", "PSE", "CLx", "LST\nx", "x\xf3y", "x<0", "x>y", "x>0",  "ME\nNU", "f", "g", "<", ">", "LST\nx", "x\1y", "x\1" "0", "x=y", "x=0" },
} };
static void pad_cell(int i, bool down)
{
	const char *s = page == PAD_MENU ? "" : caps[m16][page][i], *l[2] = { s, "" }; int len[2] = { 0, 0 }, r, x, n = 0; u16 row[24], fg, bg;
	bool wide = page == PAD_MENU;                   /* four big keys */
	static const char *const menu[4] = { "\x18", "\x19", "ENTER", "BACK" };
	bool enter = !wide && i == 25;                  /* one key, two cells high */
	int w = wide ? 60 : 24, h = wide ? 96 : enter ? 48 : 24, x0 = i % (wide ? 4 : 10) * w, y0 = wide ? 0 : i / 10 * 24, lines;
	static u16 line[60];
	if (!wide && i == 35) return;                   /* its lower half */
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
	if (p == page) return;
	page = p;
	if (page == PAD_NONE || !pad) return;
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
	if (page != PAD_MENU && pad_down == 35) pad_down = 25;
	pad_cell(pad_down, true);
	if (page == PAD_MENU) { static const u8 k[4] = { K_UP, K_DOWN, K_ENTER, K_BACK }; touched(k[pad_down]); }
	else touched(EV_PAD + pad_down);
}
/* the main screen: the keys drawn there, or in the menus whatever is under the pen */
static void scan_main(void)
{
	static int lit = -1; static bool done; int x, y, r = mt_read(&x, &y);
	if (!r) {
		if (lit >= 0 && page < PAD_MENU) face_key(lit, false);
		lit = -1; done = false;
		return;
	}
	if (r < 0 || done || page == PAD_NONE || x >= 528) return;
	done = true;                                    /* one key per touch */
	if (page == PAD_MENU) { touched(EV_TAP + (y << 10) + x); return; }
	lit = face_at(x, y);
	if (lit < 0) return;
	face_key(lit, true);
	touched(EV_PAD + lit);
}
int in_event(void)                                      /* looks at the keys and the main screen 64 times a second, at the pad 32 times */
{
	static u32 last; static u8 n; u32 t;
	static u8 tick; u8 c = *R64CNT;                 /* be quick about "nothing": a running program asks often */
	if (c != tick) {
		tick = c;
		t = ex_now();
		if (t - last >= 2) { last = t; scan_keys(t); if (++n & 1) scan_pad(); scan_main(); }
	}
	return q_in != q_out ? queue[q_out++ % 32] : -1;
}

/* ---------- the test of the main touch screen (T in the help) ---------- */
/* Three ways to notice a finger, 6 seconds each, and everything the chip says, on one screen for a photo:
 * 1 as mt_read does it, 2 positions fetched without waiting for the chip's line, 3 the OS's own driver, which leaves its touches in a ring of 256 */
#define T_HEAD (*(const volatile u32 *)0x8c02d728)
#define T_RING ((const volatile u16 *)0x8c02c728)       /* 8 words each: what, number, x, y, ... */
#define T_EMPTY 0x8009d284
static char tl[100];                                    /* the line being put together */
static void t_hex(u32 v, int n) { char *o = tl + strlen(tl); while (n--) *o++ = "0123456789ABCDEF"[v >> n * 4 & 15]; *o++ = ' '; *o = 0; }
static void t_num(int v)
{
	char b[12], *o = tl + strlen(tl); int n = 0;
	if (v < 0) { *o++ = '-'; v = -v; }
	do b[n++] = (char)('0' + v % 10); while ((v /= 10) && n < 12);
	while (n) *o++ = b[--n];
	*o++ = ' '; *o = 0;
}
static void t_out(int row, u16 fg) { text_in(6, 24 + row * 14, 86, tl, fg, C_BG); tl[0] = 0; }
static void t_regs(int row, const char *name, const u8 *r) { int i; strcpy(tl, name); for (i = 0; i < 16; i++) t_hex(r[i], 2); t_out(row, C_FG); }
static u8 t_reg(int page_, int n) { u8 v = 0; ((int (*)(int, int, u8 *))MT_REG)(page_, n, &v); return v; }
static void t_ports(u8 *p) { int i; for (i = 0; i < 16; i++) p[i] = *(volatile u8 *)(0xa4050120 + i * 2); p[16] = *(volatile u8 *)0xa40501fa; }
void in_touch_test(void)
{
	static const char *const why[] = { "found", "unknown OS", "not fitted", "not calibrated" };
	static const char *const what[] = { "1 of 3: press and HOLD the middle of the screen", "2 of 3: keep holding", "3 of 3: tap the screen again and again" };
	int step, i, x, y, was = page, seen[3] = { 0, 0, 0 }, lo[7], hi[7]; u8 r[16], first[17], now[17], moved[17], any = 0, all = 0xff; u16 d[8]; u32 t, last, head = 0; bool quit = false, ours = true, was_on = pad ? sub.touch_was_on : mt_was_on;
	for (i = 0; i < 7; i++) { lo[i] = 0xffff; hi[i] = 0; }
	memset(d, 0, sizeof d); memset(moved, 0, sizeof moved);
	strcpy(tl, "Touch chip: "); strcat(tl, why[mt_why]); strcat(tl, "  number "); t_hex((u32)mt_id, 4);
	strcat(tl, " OS driver was "); t_num(was_on);
	strcat(tl, " calibration "); for (i = 0; i < 4; i++) t_num((int)MT_CAL[i]);
	t_out(2, C_FG);
	if (!mt_on) return;
	t_regs(3, "Registers before  ", mt_before);
	for (i = 0; i < 16; i++) r[i] = t_reg(0, i);
	t_regs(4, "Registers after   ", r);
	strcpy(tl, "Second page       "); for (i = 0; i < 8; i++) t_hex(t_reg(1, i), 2);
	strcat(tl, " stored "); for (i = 0; i < 3; i++) t_hex(((const volatile u16 *)0x8c000066)[i], 4);
	t_out(5, C_FG);
	MT_CALL(MT_START);
	t_ports(first);
	for (step = 0; step < 3 && !quit; step++) {
		text_in(6, 24, 86, what[step], C_ERR, C_BG);
		if (step == 2) {
			mt_close();
			if (pad) ss_close(&sub);
			ours = false;
			if (!MT_OSFLAG) MT_CALL(MT_DRV_ON);
			head = T_HEAD;
		}
		for (t = last = ex_now(), i = 0; ex_now() - t < 6 * 128; ) {
			if (ex_now() - last < 2) continue;
			last = ex_now(); i++;
			scan_keys(last);
			while (q_in != q_out) if (queue[q_out++ % 32] == K_BACK) quit = true;
			if (quit) break;
			t_ports(now); for (x = 0; x < 17; x++) moved[x] |= now[x] ^ first[x];
			if (step == 0) {
				seen[0] += MT_CALL(MT_PEN) != 0;
				mt_read(&x, &y);
				if (!(i & 7)) { u8 s = t_reg(0, 13); any |= s; all &= s; }
			} else if (step == 1 && !(i & 7)) {
				((int (*)(int))MT_COMMAND)(0x84);
				((int (*)(u16 *))MT_DATA)(d);
				((int (*)(int))MT_COMMAND)(0x80);
				seen[1]++;
				for (x = 0; x < 7; x++) { if (d[x] < lo[x]) lo[x] = d[x]; if (d[x] > hi[x]) hi[x] = d[x]; }
			} else if (step == 2 && T_HEAD != head) { head = T_HEAD; seen[2]++; }
			if (i & 31) continue;
			os_wake();
			strcpy(tl, "1  line down "); t_num(seen[0]); strcat(tl, " readings "); t_num(mt_reads); strcat(tl, " last "); t_num(mt_raw_x); t_num(mt_raw_y);
			strcat(tl, " status "); t_hex(any, 2); t_hex(all, 2); t_out(7, C_FG);
			strcpy(tl, "2  readings "); t_num(seen[1]); strcat(tl, " last "); for (x = 0; x < 7; x++) t_hex(d[x], 4); t_out(8, C_FG);
			strcpy(tl, "   lowest  "); for (x = 0; x < 7; x++) t_hex((u32)lo[x], 4); t_out(9, C_FG);
			strcpy(tl, "   highest "); for (x = 0; x < 7; x++) t_hex((u32)hi[x], 4); t_out(10, C_FG);
			strcpy(tl, "3  driver "); t_num(MT_OSFLAG); strcat(tl, " touches "); t_num(seen[2]); strcat(tl, " last ");
			for (x = 0; x < 6; x++) t_hex(T_RING[((head - 1) & 255) * 8 + (u32)x], 4);
			t_out(11, C_FG);
			strcpy(tl, "Ports    "); for (x = 0; x < 17; x++) t_hex(first[x], 2); t_out(13, C_FG);
			strcpy(tl, "changed  "); for (x = 0; x < 17; x++) t_hex(moved[x], 2); t_out(14, C_FG);
		}
	}
	if (ours) { mt_close(); if (pad) ss_close(&sub); }      /* stopped with Back */
	if (os_is(T_EMPTY, 0x7ffc, 0x0402, 0x2f42, 0xe210)) MT_CALL(T_EMPTY);      /* the OS shouldn't act on them later */
	MT_CALL(MT_DRV_OFF);
	if (was_on) MT_CALL(MT_DRV_ON);               /* as it was before in_open */
	pad = ss_open(&sub);
	mt_open();
	page = PAD_NONE; pad_show(was);
	text_in(6, 24, 86, "Finished. Please take a photo of this screen. Then press any key.", C_ERR, C_BG);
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
	mt_open();
	return true;
}
void in_close(void)
{
	{ int x, y; u32 t = ex_now(), last = t; while (ex_now() - t < 256 && mt_read(&x, &y)) { while (ex_now() - last < 2) ; last = ex_now(); } }   /* until the pen is up */
	mt_close();
	if (pad) ss_close(&sub);
	wait_release();
	os_wake();
}
