/* The colour touch panel above the keyboard (240 x 96 visible), as a second screen for homebrew. Include after lcd.h. No copies:
 * use this file by its path (../sdload/subscr.h). How it works: XD-N4800/NOR_findings/sub_screen.md
 *
 *   ss_open(&s)              1 if this unit has the panel and its OS is understood; turns the panel on. Call before the rest
 *   ss_line(x, y, w, px)     w pixels (RGB565) at x, y. The only call that touches the panel; everything else uses it
 *   ss_fill, ss_text         rectangle, 8x12 text. Define SS_CW as 7 first for 34 characters a line instead of 30
 *   ss_touch(&s, &x, &y)     1 and the position while the panel is touched, else 0. Takes a few milliseconds
 *   ss_close(&s)             puts back the picture the OS had there and its on/off and touch state. Always call it
 *
 * We draw straight into the panel's own memory and never into the OS's copy of the picture, so ss_close() only has to ask the
 * OS to send its copy again. Coordinates outside 0-239 / 0-95 are the caller's problem, except in ss_fill.
 *
 * Models: the XD-B, XD-D and XD-N generations have the same panel code at different addresses, so there is no address table.
 * ss_open() searches the OS in flash for six pieces of code by a hash of their instructions and hardware constants, and needs to
 * find each of them exactly once. Otherwise it returns 0 and nothing has been called or changed.
 *   Works on a real unit:  XD-N4800 (CY468), with the fixed-address version of this file that came before the search
 *   Emulator only:         the OS images of CY167, CY197 (XD-B generation), CY405, CY410, CY413, CY436 (XD-D) and CY468
 *   No dump, untested:     XD-B6800 (CY163), XD-D4850 (CY425), XD-D6100 (CY423), XD-D5900MED (CY419; don't test on that one) */
#define SS_W 240
#define SS_H 96
#ifndef SS_CW
#define SS_CW 8                /* character width. 7 drops the font's first column, which only % & @ _ ~ use */
#endif
#define SS_CAL     ((volatile u32 *)0x8c000044)    /* the user's calibration: origin x, y; scale x, y (raw * 256 / pixel) */

typedef struct { u8 was_on, touch_was_on; } subscr;

#ifndef HOST                   /* PC test builds bring their own ss_open, ss_close, ss_line and ss_touch */
#define SS_FN(a, t) ((t)(a))
#define SS_ADDR    ((volatile u16 *)0xa4610080)    /* ADC results, top 10 bits */
#define SS_ADCSR2  ((volatile u16 *)0xa4610088)
#define SS_ADCCSR  ((volatile u16 *)0xa461008a)    /* bit 13 = scan running, clears itself; bit 14 = interrupt when done */

/* The code to look for, where the OS keeps its functions. op1 = the first instruction, op2 = the top half of the
 * second, n = length in instructions. */
#define SS_FROM 0x80020000
#define SS_TO   0x800c0000
enum { SS_SETUP, SS_OFF, SS_RESEND, SS_TOUCH, SS_DETECT, SS_ADCSET, SS_NSIG };
static const struct { u32 hash; u16 op1; u8 op2, n; } ss_sig[SS_NSIG] = {
	{ 0xb7748443, 0x4f22, 0x7f,  77 },   /* set the controller up if needed, then draw (4 = send the OS's picture) */
	{ 0x930e2df6, 0x4f22, 0xd1,  32 },   /* display off */
	{ 0xb3893587, 0x2fa6, 0x2f,  39 },   /* send the OS's whole picture to the panel */
	{ 0x5abb7a53, 0x4f22, 0x7f, 100 },   /* touch driver off, touch driver on */
	{ 0xaad2c912, 0x4f22, 0xd2,  97 },   /* pen detection on, off, pen down? */
	{ 0x3cb27492, 0x2fe6, 0x4f,  41 },   /* set the ADC up for the panel */
};
static u32 ss_at[SS_NSIG] = { 1 };                 /* where they were found; 0 = not there. (The 1 keeps it out of .bss) */

/* Offsets in the code above. The hashes cover all of these */
#define SS_STATE   (*(volatile u32 *)ss_lit(ss_at[SS_SETUP] + 0x0e))    /* bit 0 = controller set up, bit 1 = display on */
#define SS_ON      ss_target(ss_at[SS_SETUP] + 0x90)   /* set-up ends by jumping to "display on" */
#define SS_ROW     ss_target(ss_at[SS_RESEND] + 0x2e)  /* (x, y, w, pixels): sends one row, interrupts masked while it runs */
#define SS_T_OFF   ss_at[SS_TOUCH]                     /* OS touch driver off / on, and its flag */
#define SS_T_ON    (ss_at[SS_TOUCH] + 0x80)
#define SS_T_FLAG  (*(volatile u8 *)ss_lit(ss_at[SS_TOUCH] + 0x1c))
#define SS_DET_ON  ss_at[SS_DETECT]                    /* bias the panel to sense the pen; stop that; is the pen down? */
#define SS_DET_OFF (ss_at[SS_DETECT] + 0x36)
#define SS_PEN     (ss_at[SS_DETECT] + 0x6c)

static u16 ss_op(u32 a) { return *(const volatile u16 *)a; }
/* the constant that the "mov.l @(disp,PC),Rn" at `a` loads */
static u32 ss_lit(u32 a) { return *(const volatile u32 *)(((a + 4) & ~3u) + (ss_op(a) & 0xff) * 4); }
/* where the "bra" or "bsr" at `a` goes */
static u32 ss_target(u32 a) { return a + 4 + (u32)((int)((u32)ss_op(a) << 20) >> 19); }

/* h = h * 33 + instruction, over n of them. Left out: how far away a constant or a function is, which differs between models.
 * An instruction that loads a constant adds h * 33 + the constant too, unless that's a ROM or RAM address */
static u32 ss_hash(u32 a, int n)
{
	u32 h = 0, o, k, v;
	for (; n; n--, a += 2) {
		o = ss_op(a); k = o >> 12; v = 0;
		if (k == 0xd) { v = ss_lit(a); if (v < 0xa0000000) v = 0; }
		if (k == 9) v = ss_op(a + 4 + (o & 0xff) * 2);
		if (k == 0xd || k == 9) o &= 0xff00;
		if (k == 0xa || k == 0xb) o &= 0xf000;
		h = (h * 33 + o) * 33 + v;
	}
	return h;
}
/* 1 if every piece was found once. Only reads flash */
static int ss_find(void)
{
	u32 a; int k, found = 0;
	for (k = 0; k < SS_NSIG; k++) ss_at[k] = 0;
	for (a = SS_FROM; a < SS_TO; a += 2) {
		u16 w = ss_op(a);
		if (w != 0x4f22 && (w & 0xffbf) != 0x2fa6) continue;           /* the three op1s: 4f22, 2fa6, 2fe6 */
		for (k = 0; k < SS_NSIG; k++)
			if (w == ss_sig[k].op1 && ss_op(a + 2) >> 8 == ss_sig[k].op2 && ss_hash(a, ss_sig[k].n) == ss_sig[k].hash) {
				found += ss_at[k] ? SS_NSIG : 1;       /* a second copy spoils the count */
				ss_at[k] = a;
			}
	}
	return found == SS_NSIG;
}

/* All calls to addresses found by the search go through this and ss_line (EXZIM's tests/check_calls.py relies on that) */
static __attribute__((noinline)) int ss_call(u32 at) { return SS_FN(at, int (*)(int))(4); }        /* only set-up looks at the 4 */

static int ss_open(subscr *s)
{
	if (!ss_find()) return 0;
	s->was_on = (SS_STATE & 3) == 3;
	if (!(SS_STATE & 1)) ss_call(ss_at[SS_SETUP]);              /* set up, then send the OS's picture. Does nothing on a unit without the panel */
	if (!(SS_STATE & 1)) return 0;
	if (!s->was_on) ss_call(SS_ON);
	s->touch_was_on = SS_T_FLAG;
	if (s->touch_was_on) ss_call(SS_T_OFF);        /* its interrupt handler would use the ADC at the same time as ss_touch() */
	return 1;
}

static void ss_close(subscr *s)
{
	ss_call(ss_at[SS_RESEND]);
	if (!s->was_on) ss_call(ss_at[SS_OFF]);
	if (s->touch_was_on) ss_call(SS_T_ON);
}

/* The controller holds 244 x 99 pixels; the glass shows 240 x 96 of them from (2, 1), the same offset the OS uses. */
static void ss_line(int x, int y, int w, const u16 *px)
{
	SS_FN(SS_ROW, void (*)(int, int, int, const u16 *))(x + 2, y + 1, w, px);
}
#endif

static void ss_fill(int x, int y, int w, int h, u16 c)
{
	u16 row[SS_W]; int i;
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (w > SS_W - x) w = SS_W - x;
	if (h > SS_H - y) h = SS_H - y;
	if (w <= 0) return;
	for (i = 0; i < w; i++) row[i] = c;
	for (i = 0; i < h; i++) ss_line(x, y + i, w, row);
}

static void ss_text(int x, int y, const char *s, u16 fg, u16 bg)
{
	u16 row[SS_W]; int r, i, b, n;
	for (n = 0; s[n] && x + (n + 1) * SS_CW <= SS_W; n++) ;
	if (!n) return;
	for (r = 0; r < 12; r++) {
		for (i = 0; i < n; i++) {
			char ch = s[i]; u8 g = font8x12[((ch < 0x20 || ch > 0x7e) ? 0 : ch - 0x20) * 12 + r];
			for (b = 0; b < SS_CW; b++) row[i * SS_CW + b] = (g & (1 << (SS_CW - 1 - b))) ? fg : bg;
		}
		ss_line(x, y + r, n * SS_CW, row);
	}
}

#ifndef HOST
/* ---------- touch ---------- */
static int ss_pen(void)
{
	int r;
	ss_call(SS_DET_ON); r = ss_call(SS_PEN); ss_call(SS_DET_OFF);
	return r;
}
/* The four results come as two readings of each axis, and one of each pair counts down from 0x3ff. They have to agree within
 * 64 (the OS's limit); then the mean is the position */
static int ss_axis(int up, int down, u16 *v)
{
	int d = 0x3ff - down;
	if (up - d > 64 || d - up > 64) return 0;
	*v = (u16)((up + d) >> 1);
	return 1;
}
/* one reading of the panel, raw 0-1023 each way; 0 if it isn't usable. Same steps, same order as the OS's driver, but we
 * start the scan without its interrupt and wait for it ourselves */
static void ss_adc_off(void) { *SS_ADCCSR &= 0xbfff; *SS_ADCSR2 &= 0xbfff; }
static int ss_raw(u16 *xy)
{
	u32 t;
	ss_adc_off();
	ss_call(ss_at[SS_ADCSET]);                     /* set up the four-channel scan of the panel */
	*SS_ADCCSR |= 0x2000;
	for (t = 0; (*SS_ADCCSR & 0x2000) && t < 0x20000; t++) ;
	if (*SS_ADCCSR & 0x2000) { ss_adc_off(); return 0; }
	return ss_axis(SS_ADDR[2] >> 6, SS_ADDR[3] >> 6, &xy[0]) && ss_axis(SS_ADDR[0] >> 6, SS_ADDR[1] >> 6, &xy[1]);
}
/* raw reading -> pixel, with the calibration the user made in the OS settings */
static int ss_scale(int raw, u32 origin, u32 scale)
{
	int d = raw - (int)origin, q = 0; u32 n;
	if (d < 0) return 0;
	for (n = (u32)d << 8; n >= scale && q < 256; n -= scale) q++;
	return q;
}
static int ss_touch(const subscr *s, int *x, int *y)
{
	u16 p[2], q[2]; int dx, dy;
	(void)s;
	if (!SS_CAL[2] || !SS_CAL[3] || !ss_pen()) return 0;
	if (!ss_raw(p) || !ss_raw(q) || !ss_pen()) { ss_call(SS_DET_OFF); return 0; }     /* pen lifted half way: ignore */
	dx = p[0] - q[0]; dy = p[1] - q[1];
	if (dx > 50 || dx < -50 || dy > 50 || dy < -50) return 0;                         /* the OS's own limit */
	/* calibrated positions count from 1 at the controller's first pixel, which is 2 left of and 1 above the visible area */
	dx = ss_scale((p[0] + q[0]) >> 1, SS_CAL[0], SS_CAL[2]) - 3;
	dy = ss_scale((p[1] + q[1]) >> 1, SS_CAL[1], SS_CAL[3]) - 2;
	*x = dx < 0 ? 0 : dx >= SS_W ? SS_W - 1 : dx;
	*y = dy < 0 ? 0 : dy >= SS_H ? SS_H - 1 : dy;
	return 1;
}
#endif
