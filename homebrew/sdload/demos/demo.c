/* DEMO: a little demo reel for the XD-A4800, loaded from the SD card by SDLOAD.
 * Scenes loop: title card -> plasma -> bouncing balls -> starfield (dark on white). 訳/決定 exits at any time.
 * No syscalls, direct LCD (528x320, RGB565). Timing uses the RTC seconds register. */
#ifdef HOST
#include "host_lcd.h"		/* PC preview build (tests/), not used on the device */
#else
#include "../lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
#endif
#include "sintab.h"
#include "keys.h"
#include "oswake.h"

#define W 528
#define H 320
#ifndef VH
#define VH 320		/* visible height (SCREEN.BIN showed the whole 528x320 frame is visible) */
#endif
#define RGB(r, g, b) ((u16)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

static u32 rng = 0x2545F491;		/* initialised, so it lives in the loaded image (no .bss) */
static u32 rnd(void) { rng = rng * 1664525 + 1013904223; return rng >> 8; }

/* signed divide without libgcc (the sh-elf multilib lacks the -m4a-nofpu helper) */
static int idiv(int a, int b)
{
	u32 ua = a < 0 ? -a : a, ub = b < 0 ? -b : b, q = 0, r = 0; int i;
	for (i = 31; i >= 0; i--) { r = (r << 1) | ((ua >> i) & 1); if (r >= ub) { r -= ub; q |= 1u << i; } }
	return ((a < 0) != (b < 0)) ? -(int)q : (int)q;
}

/* ---- timing ---- */
typedef struct { u8 last; int secs; } clk;
static void clk_start(clk *c) { c->last = *RSEC; c->secs = 0; }
static int clk_secs(clk *c) { u8 v = *RSEC; if (v != c->last) { c->last = v; c->secs++; } return c->secs; }

/* busy wait n loop units; returns 1 if 訳/決定 pressed */
static waker WK = { { 1 }, 0 };		/* initialised: no .bss */

/* busy wait; any key press also tells the OS to brighten the screen again */
static int delay(u32 n) { while (n--) { if (KEY_OK) return 1; if (!(n & 4095)) waker_poll(&WK); } return 0; }

/* loop units per second, measured against the RTC (same loop body as delay) */
static u32 calibrate(void)
{
	u8 s = *RSEC; u32 n = 0;
	while (*RSEC == s) { if (KEY_OK) return 0; if (++n > 0x8000000) return 3000000; }	/* RTC stuck: guess */
	s = *RSEC; n = 0;
	while (*RSEC == s) { if (KEY_OK) return 0; if (++n > 0x8000000) break; }
	return n;
}

/* ---- text ---- */
static void bigtext(int px, int py, const char *s, int sc, u16 fg, u16 bg)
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
static void ctext(int py, const char *s, int sc, u16 fg, u16 bg) { bigtext((W - slen(s) * 8 * sc) / 2, py, s, sc, fg, bg); }

static u16 hue(int i)		/* rainbow colour from a 0..255 angle */
{
	int r = sin8[i & 255] + 128, g = sin8[(i + 85) & 255] + 128, b = sin8[(i + 170) & 255] + 128;
	return RGB(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
}

/* ---- scene 1: title card ---- */
static int title(u32 *lps)
{
	int i, t;
	fill(0, 0, W, H, C_BG);
	ctext(40, "EX-WORD", 6, C_FG, C_BG);
	ctext(130, "HOMEBREW DEMO", 3, C_TITLE, C_BG);
	ctext(190, "XD-A4800  *  RUNNING FROM THE SD CARD", 1, C_HI, C_BG);
	ctext(VH - 30, "PRESS YAKU/KETTEI TO EXIT", 1, C_DIM, C_BG);
	*lps = calibrate();				/* about 1-2 s, while the title is up */
	if (!*lps) return 1;
	for (t = 0; t < 120; t++) {			/* rainbow bar sweeping under the title */
		for (i = 0; i < W; i += 8) fill(i, 222, 8, 10, hue(i / 2 + t * 6));
		if (delay(*lps / 40)) return 1;
	}
	return 0;
}

/* ---- scene 2: plasma (4x4 pixel cells, streamed to one LCD window) ---- */
static int plasma(int secs)
{
	u16 row[W / 4];
	clk c; int t = 0, cx, cy, k, x;
	fill(0, VH - 20, W, 20, C_BG);
	ctext(VH - 16, "PLASMA  -  INTEGER MATHS ON THE EX-WORD'S SH-4A", 1, C_FG, C_BG);
	clk_start(&c);
	while (clk_secs(&c) < secs) {
		int ox = 66 + (sin8[(t * 2) & 255] >> 1), oy = 37 + (sin8[(t * 3 + 64) & 255] >> 2);
		waker_poll(&WK);		/* between frames: waking sends LCD commands */
		win(0, 0, W, (VH - 20) & ~3);
		for (cy = 0; cy < (VH - 20) / 4; cy++) {
			int a = sin8[(cy * 5 - t * 2) & 255], dy = cy - oy;
			for (cx = 0; cx < W / 4; cx++) {
				int dx = cx - ox;
				int v = sin8[(cx * 4 + t) & 255] + a + sin8[((cx + cy) * 3 + t * 3) & 255]
				      + sin8[(((dx * dx + dy * dy) >> 4) - t * 4) & 255];
				row[cx] = hue((v >> 2) + t * 2);
			}
			for (k = 0; k < 4; k++)
				for (x = 0; x < W / 4; x++) { u16 p = row[x]; lw(p); lw(p); lw(p); lw(p); }
			if (KEY_OK) return 1;
		}
		t++;
	}
	return 0;
}

/* ---- scene 3: shaded bouncing balls with gravity ---- */
#define NB 7
#define TOP 24
#define MARGIN 11
typedef struct { int x, y, vx, vy, r, cr, cg, cb, inv; } ball;	/* x, y, vx, vy in 1/256 px */

static u16 ballpix(const ball *b, int px, int py)
{
	int dx = px - (b->x >> 8), dy = py - (b->y >> 8), r = b->r, hx, hy, h2, l;
	if (dx * dx + dy * dy > r * r) return 0;			/* 0 = not on this ball */
	hx = dx + r / 3; hy = dy + r / 3; h2 = hx * hx + hy * hy;
	l = 255 - ((h2 * b->inv) >> 16);			/* light from the top left */
	if (l < 40) l = 40;
	if (h2 * 25 < r * r) return 0xffff;		/* specular highlight */
	return RGB(b->cr * l >> 8, b->cg * l >> 8, b->cb * l >> 8);
}

static int balls(int secs, u32 lps)
{
	static const u8 cols[NB][3] = { {255,40,40}, {255,150,0}, {255,240,0}, {40,230,60},
					{0,220,255}, {60,90,255}, {230,60,230} };
	ball B[NB];
	clk c; int i, j, px, py;
	fill(0, 0, W, H, C_BG);
	fill(0, 0, W, TOP - 2, C_PANEL);
	bigtext(8, 5, "BOUNCING BALLS  -  7 SPRITES, GRAVITY, ELASTIC BOUNCES", 1, C_FG, C_PANEL);
	for (i = 0; i < NB; i++) {
		B[i].r = 16 + (int)(rnd() % 11);
		B[i].x = (40 + i * 70) << 8;
		B[i].y = (TOP + 40 + (int)(rnd() % 120)) << 8;
		B[i].vx = ((int)(rnd() % 600) + 250) * ((i & 1) ? -1 : 1);
		B[i].vy = 0;
		B[i].inv = idiv(200 << 16, B[i].r * B[i].r);
		B[i].cr = cols[i][0]; B[i].cg = cols[i][1]; B[i].cb = cols[i][2];
	}
	clk_start(&c);
	while (clk_secs(&c) < secs) {
		for (i = 0; i < NB; i++) {		/* move */
			ball *b = &B[i]; int r = b->r << 8;
			b->vy += 40;
			b->x += b->vx; b->y += b->vy;
			if (b->x < r) { b->x = r; b->vx = -b->vx; }
			if (b->x > (W << 8) - r) { b->x = (W << 8) - r; b->vx = -b->vx; }
			if (b->y > (VH << 8) - r) { b->y = (VH << 8) - r; b->vy = -b->vy; }
			if (b->y < (TOP << 8) + r) { b->y = (TOP << 8) + r; b->vy = -b->vy; }
			if (b->vy > (MARGIN - 1) << 8) b->vy = (MARGIN - 1) << 8;
			if (b->vy < -((MARGIN - 1) << 8)) b->vy = -((MARGIN - 1) << 8);
		}
		for (i = 0; i < NB; i++)		/* swap velocities when two balls meet (equal masses) */
			for (j = i + 1; j < NB; j++) {
				int dx = (B[j].x - B[i].x) >> 8, dy = (B[j].y - B[i].y) >> 8, rr = B[i].r + B[j].r;
				int closing = (B[j].vx - B[i].vx) * dx + (B[j].vy - B[i].vy) * dy;
				if (dx * dx + dy * dy < rr * rr && closing < 0) {
					int t = B[i].vx; B[i].vx = B[j].vx; B[j].vx = t;
					t = B[i].vy; B[i].vy = B[j].vy; B[j].vy = t;
				}
			}
		for (i = 0; i < NB; i++) {		/* draw: box round each ball also wipes its old position */
			ball *b = &B[i];
			int x0 = (b->x >> 8) - b->r - MARGIN, y0 = (b->y >> 8) - b->r - MARGIN;
			int x1 = x0 + 2 * (b->r + MARGIN), y1 = y0 + 2 * (b->r + MARGIN);
			if (x0 < 0) x0 = 0;
			if (y0 < TOP) y0 = TOP;
			if (x1 > W) x1 = W;
			if (y1 > VH) y1 = VH;
			win(x0, y0, x1 - x0, y1 - y0);
			for (py = y0; py < y1; py++)
				for (px = x0; px < x1; px++) {
					u16 p = ballpix(b, px, py);
					for (j = 0; !p && j < NB; j++) if (j != i) p = ballpix(&B[j], px, py);
					lw(p ? p : C_BG);
				}
		}
		if (delay(lps / 120)) return 1;
	}
	return 0;
}

/* ---- scene 4: starfield ---- */
#define NS 220
static int stars(int secs, u32 lps)
{
	short sx[NS], sy[NS], X[NS], Y[NS], Z[NS];
	clk c; int i;
	fill(0, 0, W, H, C_BG);
	for (i = 0; i < NS; i++) {
		X[i] = (short)((int)(rnd() % 2048) - 1024); Y[i] = (short)((int)(rnd() % 2048) - 1024);
		Z[i] = (short)(1 + rnd() % 1023); sx[i] = -1;
	}
	clk_start(&c);
	while (clk_secs(&c) < secs) {
		for (i = 0; i < NS; i++) {
			int z, x, y, l, s;
			if (sx[i] >= 0) fill(sx[i], sy[i], 3, 3, C_BG);
			Z[i] -= 14;
			if (Z[i] < 8) { X[i] = (short)((int)(rnd() % 2048) - 1024); Y[i] = (short)((int)(rnd() % 2048) - 1024); Z[i] = 1023; }
			z = Z[i]; x = W / 2 + idiv(X[i] * 160, z); y = VH / 2 + idiv(Y[i] * 160, z);
			if (x < 0 || x > W - 3 || y < 0 || y > VH - 3) { sx[i] = -1; continue; }
			l = z / 4; s = z < 300 ? 3 : z < 650 ? 2 : 1;
			fill(x, y, s, s, RGB(l, l, l));
			sx[i] = (short)x; sy[i] = (short)y;
		}
		ctext(VH / 2 - 12, "THANKS FOR WATCHING", 2, (hue(c.secs * 30) >> 1) & 0x7bef, C_BG);
		if (delay(lps / 80)) return 1;
	}
	return 0;
}

int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	u32 lps;
#ifdef NOIRQ
	u32 sr;
	__asm__ volatile ("stc sr,%0" : "=r"(sr));
	__asm__ volatile ("ldc %0,sr" :: "r"(sr | 0xf0) : "memory");	/* IMASK=15: OS timers (dimming, auto power off) pause */
#endif
	(void)os_arg; (void)dispatcher;
	wait_release();				/* the 訳/決定 press that opened the dictionary */
	waker_init(&WK);
	for (;;) {
		if (title(&lps)) break;
		if (plasma(12)) break;
		if (balls(15, lps)) break;
		if (stars(12, lps)) break;
	}
	fill(0, 0, W, H, C_BG);
	wait_release();
#ifdef NOIRQ
	__asm__ volatile ("ldc %0,sr" :: "r"(sr) : "memory");
#endif
	return -2;
}
