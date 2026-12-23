/* Direct LCD text output (same controller code as BARE/PROBE2 and the UPDADN tools). No .data/.bss. */
#include "font8x12.h"
#include "colors.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#define LCDC   ((volatile u16 *)0xb4000000)
#define PORTR  ((volatile u8 *)0xa405013c)
#define RSEC   ((volatile u8 *)0xa413fec2)
#define KEYSC  ((volatile u16 *)0xa44b0000)
#define KEY_OK (KEYSC[3] & (1 << 6))
#define SYNCO() __asm__ volatile (".word 0x00ab" ::: "memory")
typedef struct { int x, y; } cur;
static void lw(u16 v) { *LCDC = v; SYNCO(); }
static void lc(u16 c) { *PORTR = *PORTR & 0xef; SYNCO(); *LCDC = c; SYNCO(); *PORTR = *PORTR | 0x10; SYNCO(); }
static void win(u16 x, u16 y, u16 w, u16 h)
{
	u16 x2 = x + w - 1, y1 = y + 0x28, y2 = y1 + h - 1;
	lc(0x2a); lw(x >> 8); lw(x & 0xff); lw(x2 >> 8); lw(x2 & 0xff);
	lc(0x2b); lw(y1 >> 8); lw(y1 & 0xff); lw(y2 >> 8); lw(y2 & 0xff);
	lc(0x2c);
}
static void fill(u16 x, u16 y, u16 w, u16 h, u16 c) { u32 n = (u32)w * h; win(x, y, w, h); while (n--) lw(c); }
static void putc_(cur *c, char ch, u16 fg)
{
	const u8 *g = &font8x12[((ch < 0x20 || ch > 0x7e) ? 0 : ch - 0x20) * 12];
	int r, b;
	win(4 + c->x * 8, 4 + c->y * 12, 8, 12);
	for (r = 0; r < 12; r++)
		for (b = 7; b >= 0; b--) lw((g[r] >> b) & 1 ? fg : C_BG);
	c->x++;
}
static void puts_(cur *c, const char *s, u16 fg) { while (*s) putc_(c, *s++, fg); }
static void nl(cur *c) { c->x = 0; c->y++; }
static void hex(cur *c, u32 v) { int i; for (i = 28; i >= 0; i -= 4) putc_(c, "0123456789ABCDEF"[(v >> i) & 15], C_FG); }
static void wait_release(void) { u32 i; for (i = 0; KEY_OK && i < 0x2000000; i++) ; for (i = 0; i < 0x100000; i++) ; }
/* wait for a fresh 訳/決定 press or `secs` seconds, then for its release */
static void wait_key(int secs)
{
	int s = 0; u8 last;
	wait_release();
	last = *RSEC;
	while (s < secs) { if (KEY_OK) break; if (*RSEC != last) { last = *RSEC; s++; } }
	wait_release();
}
