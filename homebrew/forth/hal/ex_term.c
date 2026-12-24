/* ex_term.c - the EX-word's screen, keyboard, touch pad and clock for Forth. Grown out of ../../gwbasic/hal/ex_term.c.
 *
 * Screen: 80 x 25 characters of 6 x 12 pixels in the middle of the 528 x 320 screen. Below it one line shows SHIFT, small letters
 *   and a reminder. Forth writes to S; ex_show draws what changed. Text is dark on white like in all our programs.
 * Keys: the shared key map (../../keymap). SHIFT works held down, or tapped before the key. With SHIFT, Q-P are digits and
 *   the other letters are the symbols that Forth needs most.
 * Touch pad: the small screen above the keyboard has the digits and symbols, and a second page of Forth words. */
#include "ex.h"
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
void ex_clock(int t[6])
{
	u32 s = 0;
	do {
		s = *RSEC;
		t[0] = (int)bcd(*RYEAR); t[1] = (int)bcd(*RMONTH & 0x1f); t[2] = (int)bcd(*RDAY & 0x3f);
		t[3] = (int)bcd(*RHOUR & 0x3f); t[4] = (int)bcd(*RMIN & 0x7f); t[5] = (int)bcd(s & 0x7f);
	} while (s != *RSEC);
}

/* ---------- keys ---------- */
struct screen S; int S_shape; bool S_edit, ex_stop; const char *S_help;
extern int ex_count;                            /* ex_guard.c */
static bool changed;                            /* S may differ from what is on the screen */
static u8 map[KM_SIZE];
static u16 old[6], stuck[6];                    /* stuck: bits that were set at the start; ignored until they read 0 */
static bool shift, shift_used, small;           /* shift: tapped or held */
static int held = -1;                           /* the key that repeats, and when next */
static u32 repeat_at;
static int queue[64]; static unsigned q_in, q_out;
static bool status_old = true;

/* lines that have scrolled off the top. The page keys look back at them */
#define HIST 1000
static u8 hist[HIST][2][COLS]; static int hist_n, hist_at;      /* how many, where the next goes */
static int view, view_seen;                     /* lines back: wanted, and on the screen now */

void ex_roll(void)
{
	if (!S_edit) {
		memcpy(hist[hist_at][0], S.ch[0], COLS); memcpy(hist[hist_at][1], S.at[0], COLS);
		hist_at = (hist_at + 1) % HIST;
		if (hist_n < HIST) hist_n++;
		if (view && view < hist_n) view++;      /* what is being read stays where it is */
	}
	memmove(S.ch[0], S.ch[1], (ROWS - 1) * COLS); memmove(S.at[0], S.at[1], (ROWS - 1) * COLS);
	memset(S.ch[ROWS - 1], ' ', COLS); memset(S.at[ROWS - 1], S.attr, COLS);
	changed = true;
}
static void look(int by)
{
	view += by;
	if (view > hist_n) view = hist_n;
	if (view < 0) view = 0;
}
/* true if the key was for looking back. Enter and the back key only return to the present, anything else also does its job */
static bool look_key(int k, bool s)
{
	if (S_edit) return false;                   /* the editor has its own use for them */
	if (k == K_PGUP && !s) { look(ROWS - 2); return true; }
	if (k == K_PGDN && !s) { look(2 - ROWS); return true; }
	if (!view) return false;
	if (k == K_UP || k == K_DOWN) { look(k == K_UP ? 1 : -1); return true; }
	view = 0;
	return k == K_ENTER || k == K_BACK;
}

static void put(int k) { if (q_in - q_out < 64) queue[q_in++ % 64] = k; }
static void put_text(const char *s) { while (*s) put((u8)*s++); }

/* with SHIFT, A-Z: digits on the top row as printed on the keyboard, then symbols */
static const char shifted[26 + 1] = "=!;-3*/(8)\":?.9014+57@2>6<";

static void press(int k)                        /* a K_ code of keymap.h */
{
	bool s = shift;
	static const struct { u8 k; short code, with; } keys[] = {        /* key, code, code with SHIFT */
		{ K_SPACE, ' ', ' ' }, { K_DEL, 8, E_DEL }, { K_ENTER, 13, 13 }, { K_UP, E_UP, E_UP }, { K_DOWN, E_DOWN, E_DOWN },
		{ K_LEFT, E_LEFT, E_HOME }, { K_RIGHT, E_RIGHT, E_END }, { K_PGUP, E_PGUP, E_PGUP }, { K_PGDN, E_PGDN, E_PGDN },
		{ K_BACK, E_STOP, E_ESC },
	};
	u32 i;
	if (look_key(k, s)) return;
	if (k < 26) put(s ? shifted[k] : (small ? 'a' : 'A') + k);
	for (i = 0; i < sizeof keys / sizeof *keys; i++) if (k == keys[i].k) {
		int c = s ? keys[i].with : keys[i].code;
		if (c == E_STOP) { ex_stop = true; ex_count = 0; q_out = q_in; } else put(c);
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
static const char cells[41] = "1234567890=+-*/()<>\":;.,!@?'[]{}\\#$&|_\3\4";
static const char with_shift[][2] = { { '&', '%' }, { '|', '^' }, { '_', '~' }, { '\'', '`' } };
static const char *const words[20] = {
	"WORDS\r", "FILES\r", "LOAD ", "EDIT ", ".S\r", "DUP ", "DROP ", "SWAP ", "OVER ", "ROT ",
	"IF ", "ELSE ", "THEN ", "EMIT ", "CR ", "DO ", "LOOP ", "BEGIN ", "UNTIL ", "\4" };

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
		if (cells[i] == 3) s = small ? "ABC" : "abc";
		if (cells[i] == 4) s = "CMD";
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
	int x, y, i, c; static u8 up;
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
	case 3: small = !small; status_old = true; break;
	case 4: pad_page(1); return;
	default:
		c = cells[i];
		if (shift) for (x = 0; x < 4; x++) if (with_shift[x][0] == c) { c = with_shift[x][1]; break; }
		put(c);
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
}

/* ---------- screen ---------- */
#define X0 24
#define Y0 4
#define YS 307                                  /* the line below the text */
/* the 16 colours of a PC as text on white, and as a background under dark text */
static const u16 ink[16] = { 0xffff, 0x0017, 0x0400, 0x0410, 0xa000, 0x8010, 0x8a80, 0x0000,
	0x632c, 0x001f, 0x0480, 0x04b6, 0xe000, 0xc018, 0xa420, 0x0000 };
static const u16 paper[8] = { 0xffff, 0xb6ff, 0xbff7, 0xb7ff, 0xfdd7, 0xfdff, 0xf714, 0xc618 };

static u8 seen[2][ROWS][COLS]; static int seen_x, seen_y, seen_shape;   /* what is on the screen */
static u32 next_show;

static void cell_run(int row, int from, int to)
{
	int r, i, b;
	win((u16)(X0 + from * 6), (u16)(Y0 + row * 12), (u16)((to - from) * 6), 12);
	for (r = 0; r < 12; r++) for (i = from; i < to; i++) {
		int at = seen[1][row][i], f = at & 15, bg = at >> 4 & 7; u8 g = font6x12[seen[0][row][i]][r];
		u16 pb = paper[bg], pf = f == bg ? pb : !f ? ink[7] : ink[f];
		if (seen_shape && row == seen_y && i == seen_x) g = (u8)~g;
		for (b = 7; b > 1; b--) lw(g >> b & 1 ? pf : pb);
	}
}
static void status_line(void)
{
	static const char help[] = "   Back = stop   Page keys = look back   BYE = leave Forth";
	char s[COLS + 1], num[5]; int i, r, b, n = 0; const char *p;
	if (!status_old) return;
	status_old = false;
	for (p = shift ? "SHIFT " : "      "; *p; ) s[n++] = *p++;
	for (p = small ? "abc" : "ABC"; *p; ) s[n++] = *p++;
	if (view_seen) {
		for (i = view_seen, r = 4, num[4] = 0; r--; i /= 10) num[r] = i || r == 3 ? (char)('0' + i % 10) : ' ';
		for (p = num; *p; ) s[n++] = *p++;
		for (p = " lines back. Up, down, page keys: move. Enter: return"; *p; ) s[n++] = *p++;
	} else for (p = S_help ? S_help : help; *p && n < COLS; ) s[n++] = *p++;
	while (n < COLS) s[n++] = ' ';
	win(X0, YS, COLS * 6, 12);
	for (r = 0; r < 12; r++) for (i = 0; i < n; i++)
		for (b = 7; b > 1; b--) lw(font6x12[(u8)s[i]][r] >> b & 1 ? (i < 6 ? C_ERR : i < 9 || view_seen || S_help ? C_HI : C_DIM) : C_BG);
}
void ex_help(const char *s) { S_help = s; status_old = true; }

void ex_show(void)
{
	int r, i, from, x = S.x < COLS ? S.x : COLS - 1, y = S.y, shape = S_shape, back; u32 t = ex_now(); bool moved;
	static bool dirty[COLS];
	look(0);
	back = view;                                /* the keys are looked at in between and may change it */
	if (back) shape = 0;
	moved = x != seen_x || y != seen_y || shape != seen_shape;
	if (changed || moved || back != view_seen) {
		changed = false;
		for (r = 0; r < ROWS; r++) {
			const u8 *c = S.ch[r], *a = S.at[r]; bool any = false;
			if (r < back) { const u8 (*h)[COLS] = hist[(hist_at - back + r + HIST) % HIST]; c = h[0]; a = h[1]; }
			else if (back) { c = S.ch[r - back]; a = S.at[r - back]; }
			for (i = 0; i < COLS; i++) {
				/* a blank looks the same in any ink */
				u8 ca = c[i], aa = ca == ' ' ? (u8)((a[i] & 0x70) | 7) : a[i];
				dirty[i] = ca != seen[0][r][i] || aa != seen[1][r][i] || (moved && ((r == y && i == x) || (r == seen_y && i == seen_x)));
				if (dirty[i]) { any = true; seen[0][r][i] = ca; seen[1][r][i] = aa; }
			}
			if (!any) continue;
			/* the old cursor's row may come before or after the new one's: draw both with the new position */
			int ox = seen_x, oy = seen_y, os = seen_shape;
			seen_x = x; seen_y = y; seen_shape = shape;
			for (i = 0; i < COLS; i++) if (dirty[i]) {
				for (from = i; i < COLS && dirty[i]; i++) ;
				cell_run(r, from, i);
			}
			seen_x = ox; seen_y = oy; seen_shape = os;
			pump();
		}
		seen_x = x; seen_y = y; seen_shape = shape;
	}
	if (view_seen != back) status_old = true;
	view_seen = back;
	status_line();
	/* drawing takes a while on a full screen. Forth then gets at least twice that long before the next time */
	from = (int)(ex_now() - t);
	next_show = ex_now() + 2 + (u32)from * 2;
}

/* ---------- output ---------- */
static void feed(void) { if (S.y < ROWS - 1) S.y++; else ex_roll(); }
static void blank(int y, int from, int to) { memset(S.ch[y] + from, ' ', (size_t)(to - from)); memset(S.at[y] + from, S.attr, (size_t)(to - from)); }
void ex_at(int x, int y)
{
	S.x = x < 0 ? 0 : x >= COLS ? COLS - 1 : x;
	S.y = y < 0 ? 0 : y >= ROWS ? ROWS - 1 : y;
}
static void ansi(int c, const int *arg, int n)  /* the end of ESC [ arg ; arg c */
{
	static const u8 pc[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };       /* the order of colours differs */
	int i, a = n && arg[0] > 0 ? arg[0] : 1, x = S.x < COLS ? S.x : COLS - 1;
	switch (c) {
	case 'A': ex_at(x, S.y - a); break;
	case 'B': ex_at(x, S.y + a); break;
	case 'C': ex_at(x + a, S.y); break;
	case 'D': ex_at(x - a, S.y); break;
	case 'H': case 'f': ex_at(n > 1 && arg[1] > 0 ? arg[1] - 1 : 0, a - 1); break;
	case 'K': blank(S.y, x, COLS); break;
	case 'J':
		if (n && arg[0] == 2) for (i = 0; i < ROWS; i++) blank(i, 0, COLS);
		else { blank(S.y, x, COLS); for (i = S.y + 1; i < ROWS; i++) blank(i, 0, COLS); }
		break;
	case 'm':
		for (i = 0; i < (n ? n : 1); i++) {
			int v = n ? arg[i] : 0;
			if (!v) S.attr = 7;
			else if (v == 1) S.attr |= 8;
			else if (v >= 30 && v < 38) S.attr = (S.attr & 0x78) | pc[v - 30];
			else if (v >= 40 && v < 48) S.attr = (S.attr & 0x0f) | (v == 47 ? 0 : pc[v - 40] << 4);
		}
	}
}
void ex_putc(int c)
{
	static int esc, arg[4], n;                  /* esc: 1 after ESC, 2 after ESC [ */
	changed = true;
	c &= 255;
	if (esc == 1) { esc = c == '[' ? 2 : 0; n = 0; arg[0] = arg[1] = arg[2] = arg[3] = 0; if (esc) return; }
	if (esc == 2) {
		if (c >= '0' && c <= '9') { if (!n) n = 1; if (arg[n - 1] < 1000) arg[n - 1] = arg[n - 1] * 10 + c - '0'; return; }
		if (c == ';') { if (!n) n = 1; if (n < 4) n++; return; }
		esc = 0;
		ansi(c, arg, n);
		return;
	}
	switch (c) {
	case 7: return;                             /* no sound yet */
	case 8: if (S.x > 0) S.x--; return;
	case 9: do ex_putc(' '); while (S.x & 7 && S.x < COLS); return;
	case 10: S.x = 0; feed(); return;
	case 13: S.x = 0; return;
	case 27: esc = 1; return;
	}
	if (S.x >= COLS) { S.x = 0; feed(); }       /* only now, so that a full line needs no empty one after it */
	S.ch[S.y][S.x] = (u8)c; S.at[S.y][S.x] = (u8)S.attr;
	S.x++;
}

/* ---------- waiting, and what pForth calls ---------- */
bool ex_key_ready(void) { pump(); if ((int)(ex_now() - next_show) >= 0) ex_show(); return ex_stop || q_in != q_out; }
int ex_key(void)
{
	int was = S_shape;
	S_shape = 1;
	changed = true;
	while (!ex_stop && q_in == q_out) {
		pump();
		if (changed || view != view_seen || seen_shape != (view ? 0 : 1) || status_old) ex_show();
	}
	S_shape = was;
	if (ex_stop) { ex_stop = false; return E_STOP; }
	return queue[q_out++ % 64];
}
/* every 2,000 steps of a Forth program */
int ex_poll(void)
{
	static u8 last; u8 c = *R64CNT;
	ex_count = 2000;
	if (!ex_stop) {
		if (c == last) return 0;
		last = c;
		pump();
		if ((int)(ex_now() - next_show) >= 0) ex_show();
	}
	if (!ex_stop) return 0;
	ex_stop = false;
	return 1;
}
static void stop_program(void) { ex_stop = true; ex_count = 0; }        /* the next step of the program ends in "Break" */
int sdTerminalOut(char c) { ex_putc(c); return 0; }
int sdTerminalEcho(char c) { ex_putc(c); return 0; }
int sdTerminalFlush(void) { return 0; }
void sdTerminalInit(void) { }
void sdTerminalTerm(void) { }
int sdQueryTerminal(void) { return ex_key_ready() ? -1 : 0; }
int sdTerminalIn(void)
{
	int k = ex_key();
	if (k == E_STOP) { stop_program(); return 0; }
	return k;
}
int sdSleepMillis(int ms)
{
	u32 from = ex_now(), n = ms <= 0 ? 0 : (u32)((unsigned long long)(unsigned)ms * 128 / 1000);
	if (ms > 0) while (!ex_stop && ex_now() - from <= n) ex_key_ready();     /* <=: never too short */
	return 0;
}

/* ---------- a line from the keyboard ---------- */
#define LINES 32                                /* typed lines that the up key brings back */
#define LONG  256
static char past[LINES][LONG]; static int past_n;
static int line_x, line_y, line_shown;          /* where the line starts, and how many cells it had */

static void line_draw(const char *s, int n, int at)
{
	int i, p, end = n > line_shown ? n : line_shown, last = line_y * COLS + line_x + (at > n - 1 ? at : n - 1);
	while (last / COLS > ROWS - 1) { ex_roll(); line_y--; last -= COLS; }
	for (i = 0; i < end; i++) {
		p = line_y * COLS + line_x + i;
		if (p >= 0 && p < ROWS * COLS) { S.ch[p / COLS][p % COLS] = i < n ? (u8)s[i] : ' '; S.at[p / COLS][p % COLS] = (u8)S.attr; }
	}
	line_shown = n;
	p = line_y * COLS + line_x + at;
	S.x = p % COLS; S.y = p / COLS;
	changed = true;
}
static void line_run(char *to, int max, bool prompt, int *len)
{
	int n = 0, at = 0, back = 0, k;
	if (S.x >= COLS) { S.x = 0; feed(); }
	line_x = S.x; line_y = S.y; line_shown = 0;
	for (;;) {
		k = ex_key();
		if (k == 13 || k == 10) break;
		if (k == E_STOP) {
			if (!prompt) { stop_program(); n = 0; break; }
			n = at = back = 0;                      /* at the prompt there is nothing to stop: empty the line */
		}
		else if (k == 8) { if (at) { memmove(to + at - 1, to + at, (size_t)(n - at)); at--; n--; } }
		else if (k == E_DEL) { if (at < n) { memmove(to + at, to + at + 1, (size_t)(n - at - 1)); n--; } }
		else if (k == E_LEFT) { if (at) at--; }
		else if (k == E_RIGHT) { if (at < n) at++; }
		else if (k == E_HOME) at = 0;
		else if (k == E_END) at = n;
		else if (k == E_UP || k == E_DOWN) {
			int b = back + (k == E_UP ? 1 : -1);
			if (b < 0 || b > past_n || b > LINES) continue;
			back = b;
			n = 0;
			if (b) { const char *p = past[(past_n - b) % LINES]; n = (int)strlen(p); if (n > max) n = max; memcpy(to, p, (size_t)n); }
			at = n;
		}
		else if (k >= ' ' && k < 127 && n < max) { memmove(to + at + 1, to + at, (size_t)(n - at)); to[at++] = (char)k; n++; }
		line_draw(to, n, at);
	}
	line_draw(to, n, n);
	*len = n;
	if (n && n < LONG && (!past_n || strlen(past[(past_n - 1) % LINES]) != (size_t)n || memcmp(past[(past_n - 1) % LINES], to, (size_t)n))) {
		memcpy(past[past_n % LINES], to, (size_t)n);
		past[past_n % LINES][n] = 0;
		past_n++;
	}
}
int ex_accept(char *to, int max, bool prompt)
{
	int n;
	line_run(to, max, prompt, &n);
	ex_putc(' ');
	return n;
}

/* ---------- start and end ---------- */
bool ex_open(void)
{
	int i; cur c = { 1, 1 };
	os_wake();
	if (!keymap_load(KM_FILE, map) || map[K_ENTER] == KM_NONE) {
		fill(0, 0, 528, 320, C_BG);
		puts_(&c, "Forth needs the key map.", C_ERR); c.x = 1; c.y = 3;
		puts_(&c, "Run KEYMAP from the launcher first. Once per card is enough.", C_FG); c.x = 1; c.y = 5;
		puts_(&c, "KETTEI = back to the launcher", C_HI);
		wait_key(120);
		return false;
	}
	for (i = 0; i < 6; i++) { stuck[i] = KEYSC[i]; old[i] = 0; }
	S.attr = 7;
	memset(S.ch, ' ', sizeof S.ch); memset(S.at, 7, sizeof S.at);
	memset(seen[0], ' ', sizeof seen[0]); memset(seen[1], 7, sizeof seen[1]);       /* the empty screen drawn here */
	fill(0, 0, 528, 320, C_BG);
	status_line();
	pad = ss_open(&sub);
	pad_page(0);
	return true;
}
void ex_close(void)
{
	if (pad) ss_close(&sub);
	wait_release();
	os_wake();
}
