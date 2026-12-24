/* Sound for big programs (../big): square-wave notes on the built-in speaker of the XD-N4800. Include after lcd.h, in one file only.
 *
 *   snd_open()          0, or the number of the step that failed (snd_step[] has the names). Takes about 0.3 s. After a failure
 *                       everything is as it was, and the other calls do nothing
 *   snd_note(hz, n)     queue a tone of n samples (SND_RATE a second), or a pause if hz is 0. 0: the queue is full
 *   snd_left()          samples still to come
 *   snd_quiet()         stop now and forget the queue
 *   snd_vol             0 to 32000. 1500 was the best of 1500, 5000 and 16000 on a real XD-N4800
 *   snd_close()         sound chip off, everything put back. Always call it before the program ends: the OS must not be left
 *                       with a timer that points into a program that has gone
 *
 * How it works. The processor's FSI port sends samples to a sound chip (AK464x family, on the I2C bus). The port holds 128 of them,
 * 8 ms, so one of the OS's timers calls snd_feed() every 4 ms to top it up. The chip is only powered between open and close.
 *
 * Everything about the N4800 below was read in its own firmware (C468), and the parts that talk to the hardware are the
 * firmware's own functions and tables, called where they are in the ROM and only if their first words are what we expect:
 *   80076C88/CA2  sound clocks on, off          80165728  what the OS writes to the chip to start it (52 registers)
 *   80076CC0      sets up the FSI port          801657F8  the same to stop it (5)
 *   80044172...   I2C, one step each            801656B8, 80165726  the OS's normal volume; mute off
 *   80037092/0E8  timer start, stop             8C00A5BC  table of timers: state (-1 none, 0 stopped, 1 running), function,
 *                                                         time, time left. The first four have hardware of their own
 * That the port can be fed by the processor, and that the chip needs both power bits, was first shown on the XD-A4800 by
 * github.com/jisho-maniac/exword-audio-sample. No code comes from there. */
#define SND_RATE 16000
#define SND_FSI(r)  (*(volatile u32 *)(0xfe3c0000u + (r)))
#define SND_PINS_A  (*(volatile u16 *)0xa4050100u)      /* pins A0-A3 and the selector: the port's signals */
#define SND_PINS_S  (*(volatile u16 *)0xa405014eu)
#define SND_POWER1  (*(volatile u8 *)0xa4050124u)       /* bit 1 and bit 0: power of the sound chip */
#define SND_POWER2  (*(volatile u8 *)0xa4050162u)
#define SND_CLOCK   ((volatile u32 *)0xa4150008u)       /* [0], [12], [13]: the three with a stop bit for sound */
#define SND_ICSR    (*(volatile u8 *)0xa4470008u)
#define SND_TIMERS  ((volatile u32 *)0x8c00a5bcu)
#define SND_TICK    (*(volatile u8 *)0xa413fec0u)       /* 128 a second */
#define SND_ROM(a, ...) (((int (*)())(a))(__VA_ARGS__))

static const char *const snd_step[] = { "sound is on", "this unit's OS is not the one we know", "no timer to spare",
	"the sound chip does not answer", "the port does not take samples" };
static volatile int snd_vol = 1500;
static volatile u32 snd_sent, snd_calls, snd_gaps, snd_low;     /* samples, feeds, times the port ran dry, fewest left in it */
static int snd_wrote;                                           /* registers that the chip said it got: 52 when all went well */
static int snd_force;                                           /* 1: go on even if it says nothing. Only for ../sound */
static struct { u32 step, len; } snd_q[64];
static volatile u8 snd_in, snd_out;
static volatile u32 snd_len;
static u32 snd_phase, snd_now_step;
static int snd_gain, snd_room, snd_timer, snd_on;
static struct { u16 pins_a, pins_s; u8 power1, power2; u32 clock[3], timer[4]; } snd_was;

static u32 snd_mask(u32 bits)                                   /* 0xf0: no interrupts. 0x10000000: as the OS does around I2C */
{
	u32 was, now;
	__asm__ volatile ("stc sr,%0" : "=r"(was));
	now = was | bits;
	__asm__ volatile ("ldc %0,sr" : : "r"(now) : "memory");
	return was;
}
static void snd_unmask(u32 was) { __asm__ volatile ("ldc %0,sr" : : "r"(was) : "memory", "t"); }
static void snd_wait(int ticks) { u8 t = SND_TICK; while (ticks) if (SND_TICK != t) { t = SND_TICK; ticks--; } }

/* tops up the port. The timer's interrupt calls this through snd_irq */
static void __attribute__((used, noinline)) snd_feed(void)
{
	u32 have = SND_FSI(8) >> 8 & 0x1ff; int n = snd_room - (int)have, want, v, i;
	snd_calls++;
	if (have < snd_low) snd_low = have;
	if (!have) snd_gaps++;
	for (; n > 0; n--) {
		if (!snd_len) {
			if (snd_out != snd_in) { snd_now_step = snd_q[snd_out].step; snd_len = snd_q[snd_out].len; snd_out = (snd_out + 1) & 63; }
			else snd_now_step = 0;
		}
		if (snd_len) snd_len--;
		want = snd_now_step ? snd_vol : 0;              /* 2 ms from nothing to full, so that notes don't click */
		if (snd_gain < want) { snd_gain += (snd_vol >> 5) + 1; if (snd_gain > want) snd_gain = want; }
		else if (snd_gain > want) { snd_gain -= (snd_vol >> 5) + 1; if (snd_gain < want) snd_gain = want; }
		for (v = i = 0; i < 4; i++) { snd_phase += snd_now_step; v += (int)snd_phase < 0 ? -snd_gain : snd_gain; }
		v = (v >> 2) * 256 & 0xffffff;                  /* 24 bits; left, then right */
		SND_FSI(0x24) = (u32)v; SND_FSI(0x24) = (u32)v;
		snd_sent++;
	}
}
void snd_irq(void);                                             /* the OS expects a function to keep MACH and MACL */
__asm__ (".text\n\t.balign 4\n\t.global _snd_irq\n_snd_irq:\n\tsts.l pr,@-r15\n\tsts.l mach,@-r15\n\tsts.l macl,@-r15\n"
	"\tmov.l 1f,r0\n\tjsr @r0\n\tnop\n\tlds.l @r15+,macl\n\tlds.l @r15+,mach\n\tlds.l @r15+,pr\n\trts\n\tnop\n\t.balign 4\n"
	"1:\t.long _snd_feed\n");

static int snd_known(void)
{
	static const struct { u32 at; u16 w[4]; } f[] = {
		{ 0x80044172, { 0x4f22, 0xb0a0, 0x0009, 0xa083 } }, { 0x80044228, { 0x4f22, 0xb042, 0xe403, 0xd257 } },
		{ 0x8004418c, { 0x4f22, 0x7ffc, 0x2f52, 0xb0c1 } }, { 0x800441ea, { 0x4f22, 0xb08e, 0x0009, 0xa098 } },
		{ 0x8004417c, { 0x4f22, 0xb098, 0xe400, 0xb09e } }, { 0x80076c88, { 0xd53f, 0x6252, 0x9645, 0x2269 } },
		{ 0x80076ca2, { 0xd539, 0x525c, 0xe602, 0x4618 } }, { 0x80076cc0, { 0x2fc6, 0x2fd6, 0x2fe6, 0x4f22 } },
		{ 0x80037092, { 0x4f22, 0xe601, 0x3463, 0x8f23 } }, { 0x800370e8, { 0x2fe6, 0x4f22, 0x4415, 0x8d02 } },
		{ 0x80165728, { 0x2432, 0x2504, 0x2040, 0x2101 } }, { 0x801657f8, { 0x2221, 0x2201, 0x2040, 0x2100 } },
	};
	u32 i, k;
	for (i = 0; i < sizeof f / sizeof *f; i++)
		for (k = 0; k < 4; k++) if (((const volatile u16 *)f[i].at)[k] != f[i].w[k]) return 0;
	return 1;
}
/* writes n registers of the chip from a table in the ROM: two bits and five bits of the number, 8 bits of the value */
static int snd_chip(u32 table, int n)                           /* 0: the bus is stuck */
{
	int i, ok = 1, heard; u32 sr;
	for (i = 0; i < n && ok; i++) {
		u16 w = ((const volatile u16 *)table)[i];
		sr = snd_mask(0x10000000);
		SND_ROM(0x80044172); SND_ROM(0x80044228);
		SND_ROM(0x8004418c, 0x24, 0);
		SND_ROM(0x8004418c, (w >> 9 & 0x60) | (w >> 8 & 0x1f), 0); heard = !(SND_ICSR & 4);     /* 4: no answer */
		SND_ROM(0x8004418c, w & 0xff, 1); heard &= !(SND_ICSR & 4); ok = SND_ICSR >> 1 & 1;     /* 2: this byte is out */
		SND_ROM(0x800441ea); heard &= !(SND_ICSR & 4); if (SND_ICSR & 0x10) ok = 0;             /* 0x10: bus still taken */
		SND_ROM(0x8004417c);
		snd_unmask(sr);
		snd_wrote += heard;
	}
	return ok;
}
static void snd_silence(void) { u32 sr = snd_mask(0xf0); snd_in = snd_out = 0; snd_len = 0; snd_unmask(sr); }
static void snd_quiet(void) { if (snd_timer) snd_silence(); }
static u32 snd_left(void)
{
	u32 n, sr = snd_mask(0xf0); u8 i;
	n = snd_len;
	for (i = snd_out; i != snd_in; i = (i + 1) & 63) n += snd_q[i].len;
	snd_unmask(sr);
	return n;
}
static int snd_note(int hz, u32 n)
{
	u8 next = (snd_in + 1) & 63;
	if (!snd_timer || !n) return 1;
	if (next == snd_out) return 0;
	snd_q[snd_in].step = hz > 0 && hz < SND_RATE / 2 ? (u32)hz * (0x40000000u / SND_RATE) : 0;      /* a quarter of a sample */
	snd_q[snd_in].len = n;
	snd_in = next;
	return 1;
}
static void snd_close(void)
{
	volatile u32 *t = SND_TIMERS + (snd_timer - 1) * 4; int i; u32 sr;
	if (!snd_timer) return;
	snd_silence(); snd_wait(3);
	if (snd_on) snd_chip(0x801657f8, 5);
	snd_on = 0;
	SND_POWER1 = snd_was.power1; SND_POWER2 = snd_was.power2;
	SND_ROM(0x800370e8, snd_timer);
	sr = snd_mask(0xf0);
	for (i = 0; i < 4; i++) t[i] = snd_was.timer[i];
	snd_unmask(sr);
	snd_timer = 0;
	SND_ROM(0x80076cc0);                                            /* the port as the OS leaves it after a start */
	SND_ROM(0x80076ca2);
	SND_CLOCK[0] = snd_was.clock[0]; SND_CLOCK[12] = snd_was.clock[1]; SND_CLOCK[13] = snd_was.clock[2];
	SND_PINS_A = snd_was.pins_a; SND_PINS_S = snd_was.pins_s;
}
static int snd_open(void)
{
	static const u8 order[] = { 3, 2, 1, 4 };
	volatile u32 *t; int i, k, ok, id = 0; u32 sr, was;
	if (snd_timer) return 0;
	snd_wrote = 0;
	if (!snd_known()) return 1;
	/* a timer nobody has, or else one that is not running: it is given back in snd_close() */
	for (k = -1; k <= 0 && !id; k++) for (i = 0; i < 4 && !id; i++) if ((int)SND_TIMERS[(order[i] - 1) * 4] == k) id = order[i];
	if (!id) return 2;
	snd_was.pins_a = SND_PINS_A; snd_was.pins_s = SND_PINS_S; snd_was.power1 = SND_POWER1; snd_was.power2 = SND_POWER2;
	snd_was.clock[0] = SND_CLOCK[0]; snd_was.clock[1] = SND_CLOCK[12]; snd_was.clock[2] = SND_CLOCK[13];
	SND_PINS_A = snd_was.pins_a & 0xff00; SND_PINS_S = snd_was.pins_s & 0xc0ff;             /* as the OS sets them */
	SND_ROM(0x80076c88);
	SND_ROM(0x80076cc0);
	snd_room = (int)(128u << (SND_FSI(0x218) & 7)) - 4;
	if (snd_room > 252) snd_room = 252;
	SND_FSI(4) = 0x100000; SND_FSI(4) = 0x100001;                   /* empty it */
	snd_in = snd_out = 0; snd_len = 0; snd_gain = 0; snd_phase = snd_now_step = 0;
	snd_feed();
	t = SND_TIMERS + (id - 1) * 4;
	sr = snd_mask(0xf0);
	for (i = 0; i < 4; i++) snd_was.timer[i] = t[i];
	t[0] = 0; t[1] = (u32)(__UINTPTR_TYPE__)snd_irq; t[2] = t[3] = 128;      /* 4 ms, as the OS counts it: 32 to a ms */
	snd_unmask(sr);
	snd_timer = id;
	SND_ROM(0x80037092, id);
	was = snd_sent; snd_wait(8);
	if (snd_sent - was < 400) { snd_close(); return 4; }            /* 1/16 s is 1000 samples */
	SND_POWER1 = snd_was.power1 | 2; SND_POWER2 = snd_was.power2 | 1;
	snd_wait(6);
	/* the last two switch the speaker on: later, and one at a time, so that it starts with silence and not with a click */
	snd_on = 1;
	ok = snd_chip(0x80165728, 50) && (snd_wrote >= 40 || snd_force);
	if (ok) { snd_wait(6); ok = snd_chip(0x8016578c, 1); snd_wait(6); }
	ok = ok && snd_chip(0x8016578e, 1);
	i = snd_wrote;
	ok = ok && snd_chip(0x801656b8, 1) && snd_chip(0x80165726, 1);
	if (!ok) snd_close();
	snd_wrote = i;
	if (!ok) return 3;
	snd_wait(4);
	snd_low = 999; snd_gaps = 0;
	return 0;
}
