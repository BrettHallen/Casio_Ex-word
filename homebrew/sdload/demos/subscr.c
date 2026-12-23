/* SUBSCR: draws on the XD-N4800's small touch panel. Page 1 = test card, page 2 = sketch pad.
 * 訳/決定 = next page, then exit. Writes nothing to the unit or the card. */
#include "../lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
#include "../oswake.h"
#include "../subscr.h"

#define IDLE 120               /* seconds without a touch or key before it exits */
static const u16 ink[] = { 0x0000, 0xf800, 0x07e0, 0x001f, 0xffe0 };

static void at(int x, int y, const char *s, u16 fg) { cur c; c.x = x; c.y = y; puts_(&c, s, fg); }
static void num(int x, int y, int v)
{
	char b[5]; int i, d;
	for (i = 3; i >= 0; i--) { for (d = 0; v >= 10; d++) v -= 10; b[i] = (char)('0' + v); v = d; }
	b[4] = 0;
	at(x, y, b, C_HI);
}

static void test_card(void)
{
	static const u16 bar[] = { 0xf800, 0x07e0, 0x001f, 0x07ff, 0xf81f, 0xffe0, 0x0000, 0xffff };
	u16 row[232]; int i, y;
	ss_fill(0, 0, SS_W, SS_H, 0xf800);                         /* 1-pixel red frame: all four sides should show */
	ss_fill(1, 1, SS_W - 2, SS_H - 2, C_BG);
	ss_text(16, 5, "EX-word sub-screen 240x96", C_FG, C_BG);
	for (i = 0; i < 8; i++) ss_fill(4 + i * 29, 21, 29, 22, bar[i]);
	for (i = 0; i < 232; i++) row[i] = (u16)((i >> 3) << 11 | (i >> 2) << 5 | i >> 3);      /* black -> grey -> white */
	for (y = 46; y < 60; y++) ss_line(4, y, 232, row);
	for (i = 0; i < 232; i++) row[i] = (u16)(31 - (i >> 3));                                /* blue -> black */
	for (y = 62; y < 76; y++) ss_line(4, y, 232, row);
	ss_text(4, 80, "R  G  B  cyan pink yel blk wh", C_FG, C_BG);
}

static void pad_clear(void) { ss_fill(0, 18, SS_W, SS_H - 18, C_BG); }
static void toolbar(int sel)
{
	int i;
	ss_fill(0, 0, SS_W, 17, C_BG);
	for (i = 0; i < 5; i++) {
		ss_fill(i * 32, 0, 30, 16, ink[i]);
		if (i == sel) ss_fill(i * 32 + 11, 5, 8, 6, C_BG);
	}
	ss_fill(164, 0, 76, 16, C_SEL);
	ss_text(182, 2, "CLEAR", C_FG, C_SEL);
	ss_fill(0, 17, SS_W, 1, C_DIM);
}

/* joins two touch positions with 3x3 dots */
static void stroke(int x0, int y0, int x1, int y1, u16 c)
{
	int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1, e = dx - dy;
	for (;;) {
		int t = y0 - 1 < 18 ? 18 : y0 - 1;
		ss_fill(x0 - 1, t, 3, y0 + 2 - t, c);
		if (x0 == x1 && y0 == y1) return;
		t = 2 * e;
		if (t > -dy) { e -= dy; x0 += x1 > x0 ? 1 : -1; }
		if (t < dx)  { e += dx; y0 += y1 > y0 ? 1 : -1; }
	}
}

int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	subscr s; int x, y, lx = 0, ly = 0, down = 0, sel = 0, t = 0; u8 last;
	(void)os_arg; (void)dispatcher;
	os_wake();
	fill(0, 0, 528, 320, C_BG);
	at(2, 1, "SUBSCR - drawing on the small touch panel", C_TITLE);
	if (!ss_open(&s)) {
		at(2, 4, "This firmware isn't one it knows (XD-N4800, CY468). Nothing was changed.", C_ERR);
		wait_key(30);
		return -2;
	}
	at(2, 3, s.was_on ? "Panel was on when we started" : "Panel was off when we started", C_DIM);
	at(2, 4, s.touch_was_on ? "OS touch driver was on (paused while this runs)" : "OS touch driver was off", C_DIM);
	at(2, 5, "Calibration", C_DIM);
	num(14, 5, (int)SS_CAL[0]); num(19, 5, (int)SS_CAL[1]); num(24, 5, (int)SS_CAL[2]); num(29, 5, (int)SS_CAL[3]);
	at(2, 8, "1. Test card: red frame on all four sides, named colour bars,", C_FG);
	at(2, 9, "   a smooth grey ramp and a blue ramp.", C_FG);
	at(2, 11, "YAKU/KETTEI = sketch pad", C_HI);
	test_card();
	wait_key(IDLE);
	os_wake();

	fill(0, 100, 528, 60, C_BG);
	at(2, 8, "2. Sketch pad: draw with the stylus. Tap a colour or CLEAR.", C_FG);
	at(2, 11, "YAKU/KETTEI = exit, and the OS's picture should come back", C_HI);
	at(2, 14, "Touch x      y", C_DIM);
	toolbar(sel); pad_clear();
	last = *RSEC;
	while (!KEY_OK && t < IDLE) {
		if (*RSEC != last) { last = *RSEC; t++; }
		if (!ss_touch(&s, &x, &y)) { down = 0; continue; }
		t = 0;
		if (!down) os_wake();
		num(10, 14, x); num(17, 14, y);
		if (y >= 18) stroke(down ? lx : x, down ? ly : y, x, y, ink[sel]);
		else if (!down) { if (x < 160) toolbar(sel = x >> 5); else pad_clear(); }
		down = y >= 18; lx = x; ly = y;
		if (y < 18) while (ss_touch(&s, &x, &y) && !KEY_OK) ;      /* one tap = one choice */
	}
	ss_close(&s);
	wait_release();
	fill(0, 0, 528, 320, C_BG);
	return -2;
}
