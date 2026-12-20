/* SCREEN: measures the visible LCD area. Draws the full 528x320 frame as a red border, a line every 10 px
 * (white every 50 px) labelled with its y (left) or x (bottom) coordinate. Read off the last visible labels.
 * 訳/決定 to exit. */
#include "../lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");

static void text(int px, int py, const char *s, u16 fg)
{
	for (; *s; s++, px += 8) {
		const u8 *g = &font8x12[(*s - 0x20) * 12];
		int r, b;
		if (px > 520 || py > 308 || px < 0 || py < 0) return;
		win(px, py, 8, 12);
		for (r = 0; r < 12; r++) for (b = 7; b >= 0; b--) lw((g[r] >> b) & 1 ? fg : 0);
	}
}
static void num(int px, int py, int v, u16 fg)
{
	char s[4]; int i = 3;
	s[3] = 0;
	do { s[--i] = '0' + v % 10; v /= 10; } while (v && i);
	text(px, py, &s[i], fg);
}

int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	int v;
	(void)os_arg; (void)dispatcher;
	wait_release();
	fill(0, 0, 528, 320, 0);
	for (v = 10; v < 320; v += 10) {		/* horizontal lines + y labels */
		fill(60, v, 400, 1, v % 50 ? 0x4208 : 0xffff);
		if (v % 20 == 0 || v > 260) num(30, v - 6 < 0 ? 0 : (v - 6 > 308 ? 308 : v - 6), v, v % 50 ? 0xffe0 : 0xffff);
	}
	for (v = 0; v < 528; v += 50) {			/* vertical lines + x labels near the bottom */
		fill(v, 0, 1, 320, 0x07e0);
		num(v + 2, 220, v, 0x07e0);
	}
	fill(0, 0, 528, 2, 0xf800); fill(0, 318, 528, 2, 0xf800);	/* red border = full 528x320 frame */
	fill(0, 0, 2, 320, 0xf800); fill(526, 0, 2, 320, 0xf800);
	text(140, 120, "VISIBLE AREA TEST: last y line you", 0xffff);
	text(140, 134, "can see = visible height", 0xffff);
	text(140, 150, "YAKU/KETTEI to exit", 0x8410);
	wait_key(600);
	fill(0, 0, 528, 320, 0);
	return -2;
}
