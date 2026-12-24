/* ex_term.c - the EX-word's screen, keyboard, touch pad and clock for GW-BASIC.
 *
 * Screen: 80 x 25 characters of 6 x 12 pixels in the middle of the 528 x 320 screen, or 40 x 25 of 12 x 12. Below it one line
 *   shows SHIFT, small letters and a reminder. Only characters that changed are drawn. Text is dark on white like in all
 *   our programs, so BASIC's 16 colours are swapped for ones that can be read that way. SCREEN 1 and 2 keep the real colours.
 * Keys: the shared key map (../../keymap). SHIFT works held down, or tapped before the key. With SHIFT, Q-P are digits and
 *   the other letters are the symbols that BASIC needs most.
 * Touch pad: the small screen above the keyboard has all symbols, digits, and a second page of BASIC words. */
#include "ex.h"
#include <string.h>
#include "../core/screen.h"
#include "../../sdload/oswake.h"
#define SS_CW 7
#include "../../sdload/subscr.h"
#include "../../keymap/keymap.h"
#include "font.h"

/* ---------- clock ---------- */
#define R64CNT ((volatile u8 *)0xa413fec0)      /* 1/128 seconds, 7 bits */
#define RMIN   ((volatile u8 *)0xa413fec4)
#define RHOUR  ((volatile u8 *)0xa413fec6)
#define RDAY   ((volatile u8 *)0xa413feca)
#define RMONTH ((volatile u8 *)0xa413fecc)
#define RYEAR  ((volatile u16 *)0xa413fece)
#define DAY    (86400u * 128)
static u32 bcd(u32 v) { return (v >> 12 & 15) * 1000 + (v >> 8 & 15) * 100 + (v >> 4 & 15) * 10 + (v & 15); }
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
void hal_clock(int t[6])
{
	u32 s = 0;
	do {
		s = *RSEC;
		t[0] = (int)bcd(*RYEAR); t[1] = (int)bcd(*RMONTH & 0x1f); t[2] = (int)bcd(*RDAY & 0x3f);
		t[3] = (int)bcd(*RHOUR & 0x3f); t[4] = (int)bcd(*RMIN & 0x7f); t[5] = (int)bcd(s & 0x7f);
	} while (s != *RSEC);
}

/* ---------- keys ---------- */
static u8 map[KM_SIZE];
static u16 old[6], stuck[6];                    /* stuck: bits that were set at the start; ignored until they read 0 */
static bool shift, shift_used, small, stop;     /* shift: tapped or held; stop: the break key */
static int held = -1;                           /* the key that repeats, and when next */
static u32 repeat_at;
static int queue[64]; static unsigned q_in, q_out;
static bool status_old = true;

/* lines that have scrolled off the top. The page keys look back at them */
#define HIST 1000
static u8 hist[HIST][2][80]; static int hist_n, hist_at, hist_w;        /* how many, where the next goes, their width */
static int view, view_seen;                     /* lines back: wanted, and on the screen now */
static int seen_w = -1;                         /* what is on the screen: 80 or 40 columns, or -1 for a picture */

void hal_scrolled(const uint8_t *ch, const uint8_t *at, int w)
{
	if (w != hist_w) { hist_n = 0; hist_w = w; }
	memcpy(hist[hist_at][0], ch, (size_t)w); memcpy(hist[hist_at][1], at, (size_t)w);
	hist_at = (hist_at + 1) % HIST;
	if (hist_n < HIST) hist_n++;
	if (view && view < hist_n) view++;          /* what is being read stays where it is */
}
static void look(int by)
{
	view += by;
	if (view > (S.linlen == hist_w ? hist_n : 0)) view = S.linlen == hist_w ? hist_n : 0;
	if (view < 0) view = 0;
}
/* true if the key was for looking back. Enter and the back key only return to the present, anything else also does its job */
static bool look_key(int k, bool s)
{
	if (seen_w < 0) return false;               /* in a picture these are ordinary keys */
	if (k == K_PGUP && !s) { look(23); return true; }
	if (k == K_PGDN && !s) { look(-23); return true; }
	if (!view) return false;
	if (k == K_UP || k == K_DOWN) { look(k == K_UP ? 1 : -1); return true; }
	view = 0;
	return k == K_ENTER || k == K_BACK;
}

static void put(int k) { if (q_in - q_out < 64) queue[q_in++ % 64] = k; }
static void put_text(const char *s) { while (*s) put((u8)*s++); }

/* with SHIFT, A-Z: digits on the top row as printed on the keyboard, then symbols */
static const char shifted[26 + 1] = "=,;-3*/(8)\":?.9014+57$2>6<";

static void press(int k)                        /* a K_ code of keymap.h */
{
	bool s = shift;
	static const int plain[][3] = {       /* key, code, code with SHIFT */
		{ K_SPACE, ' ', ' ' }, { K_DEL, 8, KEY_FUNC + 127 }, { K_ENTER, 13, 13 },
	};
	static const struct { u8 k; int code, with; } move[] = {
		{ K_UP, KEY_FUNC + 30, KEY_FUNC + 30 }, { K_DOWN, KEY_FUNC + 31, KEY_FUNC + 31 },
		{ K_LEFT, KEY_FUNC + 29, KEY_FUNC + 2 }, { K_RIGHT, KEY_FUNC + 28, KEY_FUNC + 6 },          /* SHIFT: a word */
		{ K_PGUP, KEY_FUNC + 11, KEY_FUNC + 11 }, { K_PGDN, KEY_FUNC + 14, KEY_FUNC + 14 },         /* home; end */
		{ K_BACK, KEY_BREAK, KEY_FUNC + 21 },                                                       /* SHIFT: Esc */
	};
	u32 i;
	if (look_key(k, s)) return;
	if (k < 26) put(s ? shifted[k] : (small ? 'a' : 'A') + k);
	for (i = 0; i < sizeof plain / sizeof *plain; i++) if (k == plain[i][0]) put(plain[i][s ? 2 : 1]);
	for (i = 0; i < sizeof move / sizeof *move; i++) if (k == move[i].k) {
		int c = s ? move[i].with : move[i].code;
		if (c == KEY_BREAK) { stop = true; q_out = q_in; } else put(c);
	}
}
static void pad_page(int n);
static int page;

static void scan_keys(u32 t)
{
	u16 now[6]; int w, b, k; bool hit = false;
	for (w = 0; w < 6; w++) { now[w] = KEYSC[w]; stuck[w] &= now[w]; now[w] &= (u16)~stuck[w]; }
	/* SHIFT first, so that it counts for a key found in the same look */
	if (map[K_SHIFT] < KM_TOUCH) {
		w = map[K_SHIFT] >> 4; b = 1 << (map[K_SHIFT] & 15);
		if (now[w] & b && !(old[w] & b)) { shift = !shift; shift_used = false; status_old = hit = true; }
		if (!(now[w] & b) && old[w] & b && shift_used) { shift = false; status_old = true; }
	}
	for (w = 0; w < 6; w++) {
		u16 fresh = now[w] & (u16)~old[w];
		old[w] = now[w];
		for (b = 0; b < 16; b++) if (fresh >> b & 1) {
			k = keymap_fold(keymap_find(map, w * 16 + b));
			hit = true;
			if (k < 0 || k == K_SHIFT) continue;
			if (k == K_AUDIO) { pad_page(!page); continue; }
			press(k);
			held = k == K_BACK || k == K_ENTER ? -1 : w * 16 + b;
			repeat_at = t + 64;
			if (map[K_SHIFT] < KM_TOUCH && now[map[K_SHIFT] >> 4] >> (map[K_SHIFT] & 15) & 1) shift_used = true;
			else if (shift) { shift = false; status_old = true; held = -1; }        /* tapped SHIFT is for one key */
		}
	}
	if (held >= 0) {
		if (!(now[held >> 4] >> (held & 15) & 1)) held = -1;
		else if ((int)(t - repeat_at) >= 0) { if (q_in == q_out) press(keymap_fold(keymap_find(map, held))); repeat_at = t + 8; hit = true; }
	}
	if (hit) os_wake();
}

/* ---------- touch pad ---------- */
static subscr sub; static bool pad;
static int pad_down = -1;                       /* the cell under the pen, or -1 */
#define PEN 99                                  /* the pen is down, but no cell shows it */
static const char cells[41] = "1234567890=+-*/^()<>\"$%:;,.?!#\1\2'&\\@_\3 \4";
static const char *const words[20] = {
	"RUN\r", "LIST ", "LOAD\"", "SAVE\"", "FILES\r", "PRINT ", "INPUT ", "IF ", "THEN ", "GOTO ",
	"FOR ", "TO ", "NEXT ", "GOSUB ", "RETURN", "EDIT ", "CONT\r", "CLS", "NEW", "\4" };

static void pad_cell(int i, bool down)
{
	int wide = page ? 48 : 24, cols = 240 / wide, x = i % cols * wide, y = i / cols * 24, n; char t[8];
	const char *s = t; u16 bg = down ? C_HI : C_BG, fg = down ? C_BG : C_FG;
	if (page) {
		for (n = 0; n < 7 && (u8)words[i][n] > ' '; n++) t[n] = words[i][n];
		t[n] = 0;
		if (words[i][0] == 4) s = "1 2 3";
	} else {
		t[0] = cells[i]; t[1] = 0;
		if (cells[i] == 1) s = "ESC";
		if (cells[i] == 2) s = "INS";
		if (cells[i] == 3) s = small ? "ABC" : "abc";
		if (cells[i] == 4) s = "CMD";
		if (cells[i] == ' ') s = "SPC";
	}
	if (s != t && !down) fg = C_HI;
	ss_fill(x, y, wide, 24, C_DIM);
	ss_fill(x, y, wide - 1, 23, bg);
	for (n = 0; s[n]; n++) ;
	ss_text(x + (wide - 1 - n * SS_CW) / 2, y + 6, s, fg, bg);
}
static void pad_page(int n)
{
	int i;
	page = n;
	if (pad_down >= 0) pad_down = PEN;          /* the pen is still down from the other page: wait until it is lifted */
	if (pad) for (i = 0; i < (page ? 20 : 40); i++) pad_cell(i, false);
}
static void scan_pad(void)
{
	int x, y, i; static u8 up;
	if (!pad) return;
	if (!ss_touch(&sub, &x, &y)) {
		if (pad_down >= 0 && ++up > 1) { if (pad_down != PEN) pad_cell(pad_down, false); pad_down = -1; }
		return;
	}
	up = 0;
	if (pad_down >= 0) return;                  /* one key per touch */
	view = 0;
	i = y / 24 * (page ? 5 : 10) + x / (page ? 48 : 24);
	pad_cell(i, true);
	pad_down = i;
	os_wake();
	if (page) { if (words[i][0] == 4) pad_page(0); else put_text(words[i]); return; }
	switch (cells[i]) {
	case 1: put(KEY_FUNC + 21); break;
	case 2: put(KEY_FUNC + 18); break;
	case 3: small = !small; status_old = true; break;
	case 4: pad_page(1); return;
	default:
		if (shift && i < 10) put(KEY_TWO + (128 << 8) + 32 + i);        /* SHIFT + 1 to 0: F1 to F10 */
		else put(cells[i]);
	}
	if (shift && !shift_used) { shift = false; status_old = true; }
}

static void pump(void)                          /* look at the keys 64 times a second, at the pad 32 times */
{
	static u32 last; static u8 n; u32 t = ex_now();
	if (t - last < 2) return;
	last = t;
	scan_keys(t);
	if (++n & 1) scan_pad();
	ex_sound_tick();
}
int hal_key(bool room)
{
	pump();
	if (stop) { stop = false; return KEY_BREAK; }
	return room && q_in != q_out ? queue[q_out++ % 64] : KEY_NONE;
}
bool hal_break(void) { return stop || q_in != q_out; }

/* ---------- screen ---------- */
#define X0 24
#define Y0 4
#define PX 8                                    /* pictures: 8 pixels are left over at each side */
#define YS 307                                  /* the line below the text */
/* BASIC's colours as text on white, and as a background under dark text */
static const u16 ink[16] = { 0xffff, 0x0017, 0x0400, 0x0410, 0xa000, 0x8010, 0x8a80, 0x0000,
	0x632c, 0x001f, 0x0480, 0x04b6, 0xe000, 0xc018, 0xa420, 0x0000 };
static const u16 paper[8] = { 0xffff, 0xb6ff, 0xbff7, 0xb7ff, 0xfdd7, 0xfdff, 0xf714, 0xc618 };
static const u16 cga[16] = { 0x0000, 0x0015, 0x0540, 0x0555, 0xa800, 0xa815, 0xaaa0, 0xad55,
	0x52aa, 0x52bf, 0x57ea, 0x57ff, 0xfaaa, 0xfabf, 0xffea, 0xffff };

static u8 seen[2][25][80]; static int seen_x, seen_y, seen_shape;       /* what is on the screen */
static u8 pic_col[4]; static bool pic_shift;    /* pictures: their colors, and whether the SHIFT mark is shown */
static u32 next_tick;

static void cell_run(int row, int from, int to, bool wide)
{
	int r, i, b, w = wide ? 12 : 6;
	win((u16)(X0 + from * w), (u16)(Y0 + row * 12), (u16)((to - from) * w), 12);
	for (r = 0; r < 12; r++) for (i = from; i < to; i++) {
		int at = seen[1][row][i], f = at & 15, bg = at >> 4 & 7; u8 g = font6x12[seen[0][row][i]][r];
		u16 pb = paper[bg], pf = f == bg ? pb : !f ? ink[7] : ink[f];
		if (seen_shape && row == seen_y && i == seen_x && r >= (seen_shape == 1 ? 6 : 10)) g = (u8)~g;
		for (b = 7; b > 1; b--) { u16 c = g >> b & 1 ? pf : pb; lw(c); if (wide) lw(c); }
	}
}
static void status_line(void)
{
	static const char help[] = "   Back key = stop   Page keys = look back   SYSTEM = leave BASIC  ";
	char s[81], num[5]; int i, r, b, n = 0; const char *p;
	if (!status_old) return;
	status_old = false;
	if (seen_w < 0) {                           /* a picture leaves no room for the line: a red mark at the right edge means SHIFT */
		if (shift != pic_shift) fill(PX + 512, 140, 528 - PX - 512, 40, shift ? C_ERR : cga[pic_col[0] & 15]);
		pic_shift = shift;
		return;
	}
	for (p = shift ? "SHIFT " : "      "; *p; ) s[n++] = *p++;
	for (p = small ? "abc" : "ABC"; *p; ) s[n++] = *p++;
	if (view_seen) {
		for (i = view_seen, r = 4, num[4] = 0; r--; i /= 10) num[r] = i || r == 3 ? (char)('0' + i % 10) : ' ';
		for (p = num; *p; ) s[n++] = *p++;
		for (p = " lines back. Up, down, page keys: move. Enter: return"; *p; ) s[n++] = *p++;
		while (n < 9 + (int)sizeof help - 1) s[n++] = ' ';
	} else for (p = help; *p; ) s[n++] = *p++;
	win(X0, YS, (u16)(n * 6), 12);
	for (r = 0; r < 12; r++) for (i = 0; i < n; i++)
		for (b = 7; b > 1; b--) lw(font6x12[(u8)s[i]][r] >> b & 1 ? (i < 6 ? C_ERR : i < 9 || view_seen ? C_HI : C_DIM) : C_BG);
}
static void new_layout(int w)
{
	fill(0, 0, 528, 320, C_BG);
	seen_w = w; seen_shape = 0; status_old = true;
	memset(seen[0], ' ', sizeof seen[0]);       /* the empty screen that has just been drawn */
	memset(seen[1], 7, sizeof seen[1]);
	status_line();
}
/* drawing takes a while on a full screen. BASIC then gets at least twice that long before the next picture */
static void drawn(u32 from) { u32 t = ex_now(); next_tick = t + 2 + (t - from) * 2; }

void hal_show(const uint8_t *ch, const uint8_t *at, int stride, int x, int y, int shape)
{
	int r, i, from, w = S.linlen, back; u32 t = ex_now(); bool moved;
	if (seen_w != w) new_layout(w);
	x--; y--;
	look(0);
	back = view;                                /* the keys are looked at in between and may change it */
	if (back) shape = 0;
	moved = x != seen_x || y != seen_y || shape != seen_shape;
	for (r = 0; r < 25; r++) {
		const u8 *c = ch + (r + 1) * stride + 1, *a = at + (r + 1) * stride + 1; bool any = false;
		static bool dirty[80];
		if (back && r < 24) {                   /* the last line, with the function keys, stays */
			if (r >= back) c = ch + (r - back + 1) * stride + 1, a = at + (r - back + 1) * stride + 1;
			else { const u8 (*h)[80] = hist[(hist_at - back + r + HIST) % HIST]; c = h[0]; a = h[1]; }
		}
		for (i = 0; i < w; i++) {
			/* a blank looks the same in any ink */
			u8 ca = c[i], aa = ca == ' ' || !ca ? (u8)((a[i] & 0x70) | 7) : a[i] & 0x7f;
			dirty[i] = ca != seen[0][r][i] || aa != seen[1][r][i] || (moved && ((r == y && i == x) || (r == seen_y && i == seen_x)));
			if (dirty[i]) { any = true; seen[0][r][i] = ca; seen[1][r][i] = aa; }
		}
		if (!any) continue;
		/* the old cursor's row may come before or after the new one's: draw both with the new position */
		int ox = seen_x, oy = seen_y, os = seen_shape;
		seen_x = x; seen_y = y; seen_shape = shape;
		for (i = 0; i < w; i++) if (dirty[i]) {
			for (from = i; i < w && dirty[i]; i++) ;
			cell_run(r, from, i, w == 40);
		}
		seen_x = ox; seen_y = oy; seen_shape = os;
		pump();
	}
	seen_x = x; seen_y = y; seen_shape = shape;
	if (view_seen != back) status_old = true;
	view_seen = back;
	status_line();
	drawn(t);
}
/* the core paints when its text changes, but looking back is our own affair */
static void look_again(void) { if (view != view_seen && seen_w >= 0) scr_show(); status_line(); }
/* Pictures: 320 x 200 or 640 x 200 points become 512 x 320 pixels, the full height. A pixel covers parts of up to two points across and two
 * down, and gets their colors in proportion. `mix` has the result for every share (in fifths) and every four colors. */
static u16 mix[5][5][256];                      /* [fifths of the right point][of the lower point][upper left, right, lower left, right] */
static u8 pic_mem[200 * 640 + 4], *pic; static int pic_w;       /* what is on the screen */

static void make_mix(const uint8_t colors[4])
{
	int x, y, i, k, c; u16 v; static const u8 at[3] = { 11, 5, 0 }, max[3] = { 31, 63, 31 };
	for (x = 0; x < 5; x++) for (y = 0; y < 5; y++) for (i = 0; i < 256; i++) {
		int share[4] = { (5 - x) * (5 - y), x * (5 - y), (5 - x) * y, x * y };
		for (v = 0, k = 0; k < 3; k++) {
			int sum = 12;
			for (c = 0; c < 4; c++) sum += share[c] * (cga[colors[i >> (6 - 2 * c) & 3] & 15] >> at[k] & max[k]);
			v |= (u16)(sum / 25 << at[k]);
		}
		mix[x][y][i] = v;
	}
}
/* the first and last point that changed in a line. px and pic have the same alignment, so that four can be compared at once */
static bool changed(const u8 *now, const u8 *was, int w, int *a, int *b)
{
	int i = 0;
	while (i < w && (uintptr_t)(now + i) & 3) { if (now[i] != was[i]) goto found; i++; }
	while (i + 4 <= w && *(const u32 *)(const void *)(now + i) == *(const u32 *)(const void *)(was + i)) i += 4;
	while (i < w && now[i] == was[i]) i++;
	if (i == w) return false;
found:
	*a = i;
	for (i = w; now[i - 1] == was[i - 1]; i--) ;
	*b = i;
	return true;
}
void hal_picture(const uint8_t *px, int w, const uint8_t colors[4], const uint8_t *ch, int stride, int cols)
{
	/* pixel n of a group of 8 (or 4, across 640 points) starts in this point and has this share of the next one */
	static const u8 from8[8] = { 0, 0, 1, 1, 2, 3, 3, 4 }, next8[8] = { 0, 2, 0, 4, 1, 0, 3, 0 };
	static const u8 from4[4] = { 0, 1, 2, 3 }, next4[4] = { 1, 2, 3, 4 };
	static short from[200], to[200];
	int y, x, i, n, a, b; u32 t = ex_now(); bool all = seen_w != -1 || pic_w != w || memcmp(pic_col, colors, 4);
	(void)ch; (void)stride; (void)cols;
	view = view_seen = 0;
	if (all) {
		u16 edge = cga[colors[0] & 15];
		if (seen_w != -1 || pic_col[0] != colors[0]) { fill(0, 0, PX, 320, edge); fill(PX + 512, 0, 528 - PX - 512, 320, edge); pic_shift = false; }
		seen_w = -1; seen_shape = 0; pic_w = w;
		memcpy(pic_col, colors, 4);
		pic = pic_mem + ((uintptr_t)px & 3);
		make_mix(colors);
	}
	for (y = 0; y < 200; y++) {
		a = 0; b = w;
		if (all || changed(px + y * 640, pic + y * 640, w, &a, &b)) memcpy(pic + y * 640 + a, px + y * 640 + a, (size_t)(b - a));
		else a = w, b = 0;
		from[y] = (short)a; to[y] = (short)b;
	}
	for (y = 0; y < 320; y++) {
		int sy = y / 8 * 5 + from8[y & 7], low = next8[y & 7];
		const u8 *p = pic + sy * 640, *q = low ? p + 640 : p;
		a = from[sy]; b = to[sy];
		if (low) { if (from[sy + 1] < a) a = from[sy + 1]; if (to[sy + 1] > b) b = to[sy + 1]; }
		if (a >= b) continue;
		if (w == 320) { a = a * 8 / 5; b = (b * 8 + 4) / 5; } else { a = a * 4 / 5; b = (b * 4 + 4) / 5; }
		win((u16)(PX + a), (u16)y, (u16)(b - a), 1);
		for (x = a; x < b; x++) {
			if (w == 320) { i = (x >> 3) * 5 + from8[x & 7]; n = next8[x & 7]; } else { i = (x >> 2) * 5 + from4[x & 3]; n = next4[x & 3]; }
			lw(mix[n][low][p[i] << 6 | p[i + 1] << 4 | q[i] << 2 | q[i + 1]]);
		}
		if (!(y & 15)) pump();
	}
	status_line();
	drawn(t);
}
void hal_font(uint8_t f[256][8]) { memcpy(f, font8x8, sizeof font8x8); }

bool hal_tick(void)
{
	static u8 last; u8 c = *R64CNT;             /* this is asked before every statement, so be quick about "no" */
	if (c == last) return false;
	last = c;
	pump();
	if ((int)(ex_now() - next_tick) < 0) return stop;       /* the break key doesn't wait for the drawing */
	next_tick = ex_now() + 2;
	look_again();
	return true;
}
void hal_wait(void) { pump(); look_again(); }
void hal_idle(void) { }
/* Programs of 1983 wait with an empty loop, FOR I=1 TO 1000:NEXT, which took a PC about a second and us no time at all. So a turn of
 * a loop with nothing in it takes 1/1000 second here. Everything else runs as fast as it can. The core calls this before each statement. */
void hal_pace(void)
{
#ifndef STREAM
	static bptr was; static u32 from, turns;
	bptr p = G.savtxt;
	if (p != was) { was = p; turns = 0; return; }           /* only an empty loop comes back to the same place at once */
	p = (bptr)(p + (rd8(p) ? 1 : 5));                       /* after a colon, or after the head of the next line */
	while (rd8(p) == ' ') p++;
	if (rd8(p) != tNEXT) { was = 0; return; }
	if (!turns++) from = ex_now();
	while (!stop && (ex_now() - from) * 1000 < turns * 128) pump();
	if (turns == 1000) { turns = 1; from += 128; if ((int)(ex_now() - from) > 13) from = ex_now(); }        /* don't catch up */
#endif
}

/* ---------- start and end ---------- */
bool ex_open(void)
{
	int i; cur c = { 1, 1 };
	os_wake();
	if (!keymap_load(KM_FILE, map) || map[K_ENTER] == KM_NONE) {
		fill(0, 0, 528, 320, C_BG);
		puts_(&c, "GW-BASIC needs the key map.", C_ERR); c.x = 1; c.y = 3;
		puts_(&c, "Run KEYMAP from the launcher first. Once per card is enough.", C_FG); c.x = 1; c.y = 5;
		puts_(&c, "KETTEI = back to the launcher", C_HI);
		wait_key(120);
		return false;
	}
	for (i = 0; i < 6; i++) { stuck[i] = KEYSC[i]; old[i] = 0; }
	pad = ss_open(&sub);
	pad_page(0);
	return true;
}
void ex_close(void)
{
	ex_sound_off();
	if (pad) ss_close(&sub);
	wait_release();
	os_wake();
}
#ifndef STREAM                                  /* tests/stream.c has these for the recorded sessions */
bool hal_screen(void) { return true; }
void hal_putc(int c) { (void)c; }
void hal_flush(void) { }
int hal_getline(uint8_t *b, int n) { (void)b; (void)n; return -1; }
int hal_getc(void) { return -1; }
bool hal_wraps(void) { return false; }
#endif
