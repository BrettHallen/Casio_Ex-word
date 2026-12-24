/*
 * SNDTEST - does sound work on this unit? Plays a few beeps and a tune through ../sdload/sound.h and shows what the hardware said.
 * It writes RAM and the registers of the sound hardware, nothing on the card or in the flash, and puts the registers back.
 */
#include "lcd.h"
#include "../sdload/oswake.h"
#include "../big/big.h"
#include "../sdload/sound.h"

static int failed;
static void text(int row, const char *s, u16 col) { cur c; fill(0, (u16)(4 + row * 12), 528, 12, C_BG); c.x = 0; c.y = row; puts_(&c, s, col); }
static void at(int x, int row, const char *s, u16 col) { cur c; c.x = x; c.y = row; puts_(&c, s, col); }
static void num(int x, int row, u32 v)          /* right-aligned in 6 places */
{
	char b[7]; int i = 6;
	b[6] = 0;
	do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v && i);
	while (i) b[--i] = ' ';
	at(x, row, b, C_FG);
}
static void hexes(int x, int row, u32 v, int digits) { cur c; c.x = x; c.y = row; while (digits--) putc_(&c, "0123456789ABCDEF"[v >> digits * 4 & 15], C_FG); }
static void result(int row, int ok) { at(58, row, ok ? "OK" : "FAILED", ok ? C_OK : C_ERR); if (!ok) failed++; }
static void rest(void) { while (snd_left()) ; snd_wait(20); }
static u32 regs(void)                           /* a sum of every register that snd_open() changes */
{
	u32 s = SND_PINS_A, i;
	s = s * 31 + SND_PINS_S; s = s * 31 + SND_POWER1; s = s * 31 + SND_POWER2;
	s = s * 31 + SND_CLOCK[0]; s = s * 31 + SND_CLOCK[12]; s = s * 31 + SND_CLOCK[13];
	for (i = 0; i < 16; i++) s = s * 31 + (i % 4 == 3 ? 0 : SND_TIMERS[i]);      /* not the time left */
	return s;
}
static void beeps(void) { snd_note(440, 4800); snd_note(0, 1600); snd_note(880, 4800); snd_note(0, 1600); snd_note(1760, 4800); rest(); }

/* "Twinkle, twinkle, little star": two bars of Mozart's old tune, hertz and eighths */
static const u16 tune[][2] = { { 523, 1 }, { 523, 1 }, { 784, 1 }, { 784, 1 }, { 880, 1 }, { 880, 1 }, { 784, 2 },
	{ 698, 1 }, { 698, 1 }, { 659, 1 }, { 659, 1 }, { 587, 1 }, { 587, 1 }, { 523, 2 } };

int big_main(const struct big_env *env)
{
	int e, i; u32 before, sent, n; u8 s;
	(void)env;
	os_wake();
	fill(0, 0, 528, 320, C_BG);
	text(0, "SNDTEST: can programs make sound on this unit?", C_TITLE);
	text(1, "Listen from here on. It takes about 15 seconds.", C_FG);
	at(0, 23, "Pins", C_DIM); hexes(5, 23, SND_PINS_A, 4); hexes(10, 23, SND_PINS_S, 4);
	at(16, 23, "Power", C_DIM); hexes(22, 23, SND_POWER1, 2); hexes(25, 23, SND_POWER2, 2);
	at(29, 23, "Clocks", C_DIM); hexes(36, 23, SND_CLOCK[0], 4); hexes(41, 23, SND_CLOCK[12], 4); hexes(46, 23, SND_CLOCK[13], 4);
	at(52, 23, "Timers", C_DIM); for (i = 0; i < 4; i++) hexes(59 + i, 23, SND_TIMERS[i * 4], 1);
	before = regs();

	text(3, "1  The sound chip switches on and answers", C_FG);
	snd_force = 1;
	e = snd_open();
	num(50, 3, (u32)snd_wrote); result(3, !e && snd_wrote == 52);
	if (e) {
		text(5, "Sound did not start:", C_ERR); at(21, 5, snd_step[e], C_ERR);
		text(24, "Is everything back as it was?", C_FG); result(24, regs() == before);
		goto end;
	}
	text(4, "2  Samples a second (16000 expected)", C_FG);
	s = *RSEC; while (*RSEC == s) ;                 /* from one full second to two later */
	i = (int)snd_mask(0xf0); sent = snd_sent - (SND_FSI(8) >> 8 & 0x1ff); n = snd_calls; snd_unmask((u32)i);
	for (e = 0; e < 2; e++) { s = *RSEC; while (*RSEC == s) ; }
	i = (int)snd_mask(0xf0); sent = snd_sent - (SND_FSI(8) >> 8 & 0x1ff) - sent; n = snd_calls - n; snd_unmask((u32)i);
	num(50, 4, sent / 2); result(4, sent / 2 > 15200 && sent / 2 < 16800);
	text(5, "3  Refills a second (about 250 expected)", C_FG); num(50, 5, n / 2); result(5, n / 2 > 150);

	text(7, "Three beeps, three times. Which is best: A, B or C?", C_HI);
	text(8, "   A  quiet", C_FG); snd_vol = 1500; beeps();
	text(9, "   B  medium", C_FG); snd_vol = 5000; beeps();
	text(10, "   C  loud", C_FG); snd_vol = 16000; beeps();

	text(12, "A tune while the screen is busy. Is it smooth, or crackling?", C_HI);
	snd_vol = 5000; snd_low = 999; snd_gaps = 0;
	for (i = 0; i < (int)(sizeof tune / sizeof *tune); i++) { snd_note(tune[i][0], (u32)tune[i][1] * 5000 - 600); snd_note(0, 600); }
	for (i = 0; snd_left(); i++) fill((u16)(i % 16 * 32 + 8), 164, 24, 90, (u16)(i & 16 ? 0xb6ff : 0x0017));
	fill(0, 164, 528, 90, C_BG);
	text(13, "4  Times the sound ran dry", C_FG);
	at(0, 22, "Room for samples, fewest left", C_DIM); num(30, 22, (u32)snd_room + 4); num(37, 22, snd_low); num(50, 13, snd_gaps); result(13, !snd_gaps);
	snd_wait(20);

	text(15, "5  Everything is back as it was", C_FG);
	snd_close();
	result(15, regs() == before);
end:
	os_wake();
	text(17, failed ? "SOMETHING FAILED. Please photograph this screen." : "ALL 5 CHECKS PASSED. Please photograph this screen.", failed ? C_ERR : C_OK);
	text(18, "Then say what you heard: nothing, or beeps (A, B, C?) and a tune.", C_FG);
	text(20, "KETTEI = exit. Start it again to hear it again.", C_HI);
	wait_key(300);
	return 0;
}
