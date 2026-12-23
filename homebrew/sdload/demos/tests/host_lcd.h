/* PC shim for demo.c: emulates the LCD window/stream, the RTC seconds byte and the 訳/決定 key.
 * Virtual clock: every pixel write or key read costs 1 unit, 2,000,000 units = 1 s.
 * Dumps a PPM every 1.5 virtual seconds into frames/, presses 訳/決定 at STOP_S. */
#include <stdio.h>
#include <stdlib.h>
#include "font8x12.h"
#include "../../colors.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#define UNITS 2000000ull
#define STOP_S 58
static u16 fb[320][528];
static int wx0, wy0, wx1, wy1, px_, py_;
static unsigned long long vt, next_dump = UNITS * 3 / 2;
static int nframe;
static void dump(void)
{
	char n[64]; FILE *f; int x, y;
	sprintf(n, "frames/f%03d.ppm", nframe++);
	f = fopen(n, "wb"); fprintf(f, "P6 528 320 255\n");
	for (y = 0; y < 320; y++) for (x = 0; x < 528; x++) {
		u16 c = fb[y][x]; fputc((c >> 11) << 3, f); fputc(((c >> 5) & 63) << 2, f); fputc((c & 31) << 3, f);
	}
	fclose(f);
}
static void tick(void) { if (++vt >= next_dump) { dump(); next_dump += UNITS * 3 / 2; } }
static void win(u16 x, u16 y, u16 w, u16 h)
{
	if (x + w > 528 || y + h > 320 || !w || !h) { fprintf(stderr, "bad window %d,%d %dx%d\n", x, y, w, h); exit(1); }
	wx0 = x; wy0 = y; wx1 = x + w; wy1 = y + h; px_ = x; py_ = y;
}
static void lw(u16 v)
{
	if (py_ >= wy1) { fprintf(stderr, "write past window\n"); exit(1); }
	fb[py_][px_] = v; if (++px_ >= wx1) { px_ = wx0; py_++; }
	tick();
}
static void fill(u16 x, u16 y, u16 w, u16 h, u16 c) { u32 n = (u32)w * h; win(x, y, w, h); while (n--) lw(c); }
static u8 rsec_v;
static volatile u8 *host_rsec(void) { rsec_v = (u8)(vt / UNITS); return &rsec_v; }
#define RSEC (host_rsec())
static int host_key(void) { tick(); if (vt / UNITS >= STOP_S) { printf("exit key at %llu s, %d frames\n", vt / UNITS, nframe); return 1; } return 0; }
#define KEY_OK host_key()
static u16 host_keysc[8];
#define KEYSC host_keysc
static void wait_release(void) { }
