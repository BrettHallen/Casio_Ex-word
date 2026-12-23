/* KEYVIEW: shows the keyboard scan registers live, to map every key of the XD-A4800.
 * Words KEYSC[0..5] (0xA44B0000, u16 each) are drawn as bits; a bit that differs from the idle state is green.
 * Each new press is logged as "W<word> B<bit>". 訳/決定 is W3 B6. Hold 訳/決定 for 3 s to exit. */
#include "../lcd.h"
#include "keys.h"
#include "oswake.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");

#define NW 6
#define LOGN 10

static void dec(cur *c, int v, u16 fg) { if (v >= 10) putc_(c, '0' + v / 10, fg); putc_(c, '0' + v % 10, fg); }

int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	cur cc, *C = &cc;
	u16 idle[NW], prev[NW], now[NW];
	int logw[LOGN], logb[LOGN], nlog = 0;
	int w, b, i, held = 0;
	u8 sec;
	waker wk;
	(void)os_arg; (void)dispatcher;

	wait_release();
	waker_init(&wk);
	for (w = 0; w < NW; w++) idle[w] = prev[w] = KEYSC[w];
	fill(0, 0, 528, 320, C_BG);
	C->x = 0; C->y = 0;
	puts_(C, "KEYVIEW - press keys one at a time. Hold YAKU/KETTEI 3 s to exit", C_HI); nl(C);
	puts_(C, "Bit 15 on the left, bit 0 on the right. Green = differs from idle", C_DIM); nl(C);
	C->y = 10; puts_(C, "Presses (newest first):", C_TITLE);
	sec = *RSEC;

	for (;;) {
		for (w = 0; w < NW; w++) now[w] = KEYSC[w];
		waker_poll(&wk);

		/* bit rows */
		for (w = 0; w < NW; w++) {
			C->x = 0; C->y = 3 + w;
			puts_(C, "W", C_FG); dec(C, w, C_FG); puts_(C, " ", C_FG);
			for (b = 15; b >= 0; b--) {
				int on = (now[w] >> b) & 1, diff = ((now[w] ^ idle[w]) >> b) & 1;
				putc_(C, on ? '1' : '0', diff ? C_OK : C_DIM);
				if (b == 8) putc_(C, ' ', 0);
			}
			puts_(C, "  idle ", C_DIM);
			for (i = 12; i >= 0; i -= 4) putc_(C, "0123456789ABCDEF"[(idle[w] >> i) & 15], C_DIM);
		}

		/* log new presses: bits that just left their idle value */
		for (w = 0; w < NW; w++) {
			u16 fresh = (now[w] ^ idle[w]) & ~(prev[w] ^ idle[w]);
			for (b = 0; b < 16; b++)
				if ((fresh >> b) & 1) {
					for (i = LOGN - 1; i > 0; i--) { logw[i] = logw[i - 1]; logb[i] = logb[i - 1]; }
					logw[0] = w; logb[0] = b;
					if (nlog < LOGN) nlog++;
					for (i = 0; i < nlog; i++) {
						C->x = 2; C->y = 11 + i;
						puts_(C, "W", i ? C_FG : C_OK); dec(C, logw[i], i ? C_FG : C_OK);
						puts_(C, " B", i ? C_FG : C_OK); dec(C, logb[i], i ? C_FG : C_OK);
						puts_(C, " ", 0);
					}
				}
			prev[w] = now[w];
		}

		/* exit after 訳/決定 held for 3 RTC ticks */
		if (KEY_OK) { if (*RSEC != sec) { sec = *RSEC; if (++held >= 3) break; } }
		else { held = 0; sec = *RSEC; }
	}
	fill(0, 0, 528, 320, C_BG);
	wait_release();
	return -2;
}
