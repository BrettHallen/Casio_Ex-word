/* SNAKE: the classic grow-the-snake game, steered with the XD-A4800 cursor keys (map in keys.h).
 * Eat the red dots to grow, don't hit the walls or yourself. It speeds up as you score.
 * 訳/決定 exits at any time. No syscalls, direct LCD. */
#ifdef HOST
#include "host_lcd.h"
#else
#include "../lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
#endif
#include "sintab.h"
#include "keys.h"
#include "oswake.h"

#define W 528
#define VH 320			/* whole 528x320 frame is visible */
#define TOP 24			/* score bar height */
#define CELL 16
#define FX 8			/* playfield origin, inside a 4 px border */
#define FY 32
#define COLS 32			/* 512 px */
#define ROWS 17			/* 272 px: field ends at y 304, border to 308 */
#define BORDER 0x7bef
#define MAXLEN (COLS * ROWS)
#define RGB(r, g, b) ((u16)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
#define BG C_BG
#define BAR C_PANEL

static u32 rng = 0x2545F491;
static u32 rnd(void) { rng = rng * 1664525 + 1013904223; return rng >> 8; }

/* rainbow colour at 2/3 brightness, so every shade shows up on white */
static u16 hue(int i)
{
	int r = sin8[i & 255] + 128, g = sin8[(i + 85) & 255] + 128, b = sin8[(i + 170) & 255] + 128;
	return RGB((r * 170) >> 8, (g * 170) >> 8, (b * 170) >> 8);
}

static void text(int px, int py, const char *s, int sc, u16 fg, u16 bg)
{
	for (; *s; s++, px += 8 * sc) {
		char ch = *s;
		const u8 *g = &font8x12[((ch < 0x20 || ch > 0x7e) ? 0 : ch - 0x20) * 12];
		int r, b, i, j;
		win(px, py, 8 * sc, 12 * sc);
		for (r = 0; r < 12; r++)
			for (j = 0; j < sc; j++)
				for (b = 7; b >= 0; b--)
					for (i = 0; i < sc; i++) lw((g[r] >> b) & 1 ? fg : bg);
	}
}
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void ctext(int py, const char *s, int sc, u16 fg, u16 bg) { text((W - slen(s) * 8 * sc) / 2, py, s, sc, fg, bg); }
static void numstr(char *s, u32 v) { char t[11]; int n = 0; do { t[n++] = '0' + v % 10; v /= 10; } while (v); while (n) *s++ = t[--n]; *s = 0; }

/* loop units per RTC second (same loop shape as the game's wait) */
static u32 calibrate(void)
{
	u8 s = *RSEC; u32 n = 0;
	while (*RSEC == s) { if (KEY_OK) return 0; if (++n > 0x8000000) return 3000000; }
	s = *RSEC; n = 0;
	while (*RSEC == s) { if (KEY_OK) return 0; if (++n > 0x8000000) break; }
	return n;
}

static void cell(int c, int r, u16 col) { fill(FX + c * CELL + 1, FY + r * CELL + 1, CELL - 2, CELL - 2, col); }
static void clear(int c, int r) { fill(FX + c * CELL, FY + r * CELL, CELL, CELL, BG); }
static void food(int c, int r)
{
	clear(c, r);
	fill(FX + c * CELL + 3, FY + r * CELL + 3, CELL - 6, CELL - 6, C_ERR);
	fill(FX + c * CELL + 5, FY + r * CELL + 5, 3, 3, 0xffff);
}
static void score_bar(int score, int best)
{
	char n[12];
	fill(0, 0, W, TOP - 2, BAR);
	text(8, 5, "SNAKE   SCORE", 1, C_FG, BAR);
	numstr(n, score); text(8 + 14 * 8, 5, n, 1, C_HI, BAR);
	text(200, 5, "BEST", 1, C_FG, BAR);
	numstr(n, best); text(200 + 5 * 8, 5, n, 1, C_TITLE, BAR);
	text(W - 8 - 21 * 8, 5, "YAKU/KETTEI = EXIT", 1, C_DIM, BAR);
}

static waker WK = { { 1 }, 0 };		/* initialised: no .bss */

static const signed char DX[4] = { 1, 0, -1, 0 }, DY[4] = { 0, 1, 0, -1 };	/* right, down, left, up */

#ifdef HOST
/* preview autopilot: head for the food, avoid instant death */
static int g_fx, g_fy;
static int autopilot(const u8 *bx, const u8 *by, int head, int len, int dir)
{
	int best = dir, bd = 1 << 30, d, i;
	for (d = 0; d < 4; d++) {
		int nx = bx[head] + DX[d], ny = by[head] + DY[d], ok = 1, dist;
		if (d == (dir + 2) % 4 || nx < 0 || ny < 0 || nx >= COLS || ny >= ROWS) continue;
		for (i = 1; i < len; i++) { int k = (head - i + MAXLEN) % MAXLEN; if (bx[k] == nx && by[k] == ny) ok = 0; }
		if (!ok) continue;
		dist = (nx - g_fx) * (nx - g_fx) + (ny - g_fy) * (ny - g_fy);
		if (dist < bd) { bd = dist; best = d; }
	}
	return best;
}
#endif

/* one game; returns score, or -1 if 訳/決定 was pressed */
static int play(const u16 *idle, u32 lps, int best)
{
	u8 bx[MAXLEN], by[MAXLEN];		/* ring buffer of body cells, head at [head] */
	int head = 2, len = 3, dir = 0, want = 0, score = 0, fx, fy, i, c, r, grow = 0;
	u32 step = lps / 7, t;

	fill(0, TOP - 2, W, VH - TOP + 2, C_BG);					/* outside the field */
	fill(FX - 4, FY - 4, COLS * CELL + 8, ROWS * CELL + 8, BORDER);	/* wall */
	fill(FX, FY, COLS * CELL, ROWS * CELL, BG);
	score_bar(0, best);
	for (i = 0; i < 3; i++) { bx[i] = (u8)(5 + i); by[i] = ROWS / 2; cell(bx[i], by[i], hue(i * 12)); }
	for (;;) {				/* place food on a free cell */
		fx = (int)(rnd() % COLS); fy = (int)(rnd() % ROWS);
		for (i = 0; i < len; i++) if (bx[(head - i + MAXLEN) % MAXLEN] == fx && by[(head - i + MAXLEN) % MAXLEN] == fy) break;
		if (i == len) break;
	}
	food(fx, fy);

	for (;;) {
		/* wait one step, reading the arrows; can't reverse straight into yourself */
		for (t = 0; t < step; t++) {
			if (KEY_OK) return -1;
			if (!(t & 1023)) waker_poll(&WK);
			if (key_down(idle, K_RIGHT) && dir != 2) want = 0;
			else if (key_down(idle, K_DOWN) && dir != 3) want = 1;
			else if (key_down(idle, K_LEFT) && dir != 0) want = 2;
			else if (key_down(idle, K_UP) && dir != 1) want = 3;
		}
#ifdef HOST
		g_fx = fx; g_fy = fy; want = autopilot(bx, by, head, len, dir);
#endif
		dir = want;
		c = bx[head] + DX[dir]; r = by[head] + DY[dir];
		if (c < 0 || r < 0 || c >= COLS || r >= ROWS) break;			/* wall */
		for (i = (grow ? 0 : 1); i < len; i++) {				/* self (tail moves away unless growing) */
			int k = (head - len + 1 + i + MAXLEN) % MAXLEN;
			if (bx[k] == c && by[k] == r) break;
		}
		if (i < len) break;

		if (!grow) clear(bx[(head - len + 1 + MAXLEN) % MAXLEN], by[(head - len + 1 + MAXLEN) % MAXLEN]);
		else { len++; grow--; }
		cell(bx[head], by[head], hue(score * 9 + len * 12));	/* old head takes its body colour */
		head = (head + 1) % MAXLEN; bx[head] = (u8)c; by[head] = (u8)r;
		cell(c, r, C_FG);

		if (c == fx && r == fy) {
			score++; grow += 2;
			if (score > best) best = score;
			score_bar(score, best);
			if (step > lps / 25) step -= step / 12;			/* speed up */
			if (len + grow >= MAXLEN - 1) break;			/* board full: you win */
			for (;;) {
				fx = (int)(rnd() % COLS); fy = (int)(rnd() % ROWS);
				for (i = 0; i < len; i++) if (bx[(head - i + MAXLEN) % MAXLEN] == fx && by[(head - i + MAXLEN) % MAXLEN] == fy) break;
				if (i == len && !(fx == c && fy == r)) break;
			}
			food(fx, fy);
		}
	}
	for (i = 0; i < 6; i++) {						/* crash flash */
		u32 k;
		cell(bx[head], by[head], (i & 1) ? C_FG : C_ERR);
		for (k = 0; k < lps / 10; k++) if (KEY_OK) return -1;
	}
	return score;
}

int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	u16 idle[6];
	u32 lps, n = 0;
	int best = 0, s;
	char num[12];
	(void)os_arg; (void)dispatcher;

	wait_release();
	keys_init(idle);
	waker_init(&WK);
	fill(0, 0, W, 320, C_BG);
	ctext(50, "SNAKE", 8, C_OK, C_BG);
	ctext(160, "ARROW KEYS TO STEER  -  EAT THE RED DOTS", 1, C_FG, C_BG);
	ctext(180, "YAKU/KETTEI EXITS AT ANY TIME", 1, C_DIM, C_BG);
	lps = calibrate();
	if (!lps) goto out;
	ctext(220, "PRESS AN ARROW KEY TO START", 1, C_HI, C_BG);
#ifndef HOST
	while (!(key_down(idle, K_UP) || key_down(idle, K_DOWN) || key_down(idle, K_LEFT) || key_down(idle, K_RIGHT))) {
		if (KEY_OK) goto out;
		if (!(++n & 1023)) waker_poll(&WK);
	}
#endif
	rng ^= n * 2654435761u ^ *RSEC;		/* how long you took to press = random seed */

	for (;;) {
		s = play(idle, lps, best);
		if (s < 0) break;
		if (s > best) best = s;
		fill(64, 100, W - 128, 96, C_BG);
		ctext(112, "GAME OVER", 3, C_ERR, C_BG);
		numstr(num, s);
		text(W / 2 - 60, 156, "SCORE ", 1, C_FG, C_BG); text(W / 2 - 60 + 48, 156, num, 1, C_HI, C_BG);
		ctext(176, "UP = PLAY AGAIN   YAKU/KETTEI = EXIT", 1, C_DIM, C_BG);
#ifdef HOST
		break;
#endif
		for (n = 0; !key_down(idle, K_UP); n++) { if (KEY_OK) goto out; if (!(n & 1023)) waker_poll(&WK); }
	}
out:
	fill(0, 0, W, 320, C_BG);
	wait_release();
	return -2;
}
