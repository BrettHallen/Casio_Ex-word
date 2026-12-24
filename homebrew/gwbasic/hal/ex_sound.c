/* ex_sound.c - SOUND, PLAY and BEEP. Programs use notes as a clock, so when a note begins and ends is decided by the clock here, and is
 * the same whether or not the unit can play it. The sound itself comes from ../../sdload/sound.h. The sound chip is switched on by the
 * first note that can be heard, which takes a quarter of a second, and off again after 20 seconds without one. */
#include "ex.h"
static u32 sound_end;                           /* in 1/3200 seconds: 25 to a tick of the clock, 8 to a time unit of BASIC */
static bool sounding;
#ifdef STREAM
void ex_sound_tick(void) { }
void ex_sound_off(void) { }
bool hal_note(bool back, int hz, int time)
#else
#include "../../sdload/sound.h"
static bool on, dead; static u32 heard;
void ex_sound_tick(void) { if (on && (int)(ex_now() - heard) > 20 * 128) ex_sound_off(); }
void ex_sound_off(void) { if (on) snd_close(); on = false; }
/* the end of the queue should be `end` from now, in samples: 5 to 1/3200 second */
static void play(int hz, int n, int end)
{
	int late = (int)snd_left() + n - end;
	if (late > 400) n -= late;                      /* the clock and the samples drift apart by a hair: put that right */
	else if (late < -400) snd_note(0, (u32)-late);
	if (n > 0) snd_note(hz, (u32)n);
}
static bool note(bool back, int hz, int time);
bool hal_note(bool back, int hz, int time)
{
	bool can = hz > 0 && hz < SND_RATE / 2;         /* games play 20000 hertz to wait without a sound */
	if (can && !on && !dead) { if (snd_open()) dead = true; else on = true; }
	if (!note(back, hz, time)) return false;
	if (on) {
		play(can ? hz : 0, time * 40, (int)(sound_end - ex_now() * 25) * 5);
		if (can) heard = ex_now() + (u32)time * 8 / 25;
	}
	return true;
}
static bool note(bool back, int hz, int time)
#endif
{
	u32 t = ex_now() * 25;
	(void)hz;
	if (!sounding || (int)(sound_end - t) < 0) { sound_end = t; sounding = true; }
	if ((int)(sound_end - t) > (back ? 32 * 800 : 25)) return false;
	sound_end += (u32)time * 8;
	return true;
}
void hal_quiet(void)
{
	sounding = false;
#ifndef STREAM
	snd_quiet();
#endif
}
