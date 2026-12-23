/* The colour touch panel above the XD-N4800's keyboard (240 x 96 visible), as a second screen for homebrew. Include after
 * lcd.h. No copies: use this file by its path (../sdload/subscr.h). How it works: XD-N4800/NOR_findings/sub_screen.md
 *
 *   ss_open(&s)              1 if this firmware is known and has the panel; turns it on if needed. Call before the rest
 *   ss_line(x, y, w, px)     w pixels (RGB565) at x, y. The only call that touches the panel; everything else uses it
 *   ss_fill, ss_text         rectangle, 8x12 text
 *   ss_touch(&s, &x, &y)     1 and the position while the panel is touched, else 0. Takes a few milliseconds
 *   ss_close(&s)             puts back the picture the OS had there and its on/off and touch state. Always call it
 *
 * We draw straight into the panel's own memory and never into the OS's copy of the picture (0x8C01AC96), so ss_close() only
 * has to ask the OS to send its copy again. Coordinates outside 0-239 / 0-95 are the caller's problem, except in ss_fill.
 *
 * Addresses are from the XD-N4800 dump (OS "C468"). ss_open() compares the first four code words of every function called
 * here and returns 0 on any other firmware, so nothing is ever called blind. */
#define SS_W 240
#define SS_H 96
#define SS_FN(a, t) ((t)(a))
#define SS_MODEL   0x8007c066          /* model flags: 0x40 = has the panel */
#define SS_INITED  0x8007979c          /* 1 if the panel controller has been set up */
#define SS_IS_ON   0x800797be
#define SS_SETUP   0x80079808          /* (4): set up if needed, then send the OS's picture */
#define SS_ON      0x8007990c
#define SS_OFF     0x80079936
#define SS_RESEND  0x80079df2          /* send the OS's whole picture to the panel */
#define SS_ROW     0x80079676          /* (x, y, w, pixels): one row, interrupts masked while it runs */
#define SS_T_OFF   0x80099bf0          /* OS touch driver off / on */
#define SS_T_ON    0x80099c70
#define SS_T_FLAG  ((volatile u8 *)0x8c026d32)
#define SS_DET_ON  0x8009abc0          /* bias the panel to sense the pen */
#define SS_PEN     0x8009ac2c
#define SS_DET_OFF 0x8009abf6
#define SS_ADC_OFF 0x80024c6e
#define SS_ADC_SET 0x80024cc2          /* set up the four-channel scan of the panel */
#define SS_ADC_GET 0x80024b86          /* (u16[4]) */
#define SS_ADC_OK  0x80024a90          /* (u16[4]): the two readings of each axis agree */
#define SS_ADC_XY  0x80024a56          /* (u16 xy[2], u16[4]) */
#define SS_ADCCSR  ((volatile u16 *)0xa461008a)    /* bit 13 = scan running, clears itself */
#define SS_CAL     ((volatile u32 *)0x8c000044)    /* the user's calibration: origin x, y; scale x, y (raw * 256 / pixel) */

typedef struct { u8 was_on, touch_was_on; } subscr;

static const struct { u32 at; u16 w[4]; } ss_sig[] = {
	{ SS_MODEL, { 0x2fe6, 0x4f22, 0x7ffc, 0x9e85 } },
	{ SS_INITED, { 0x2fe6, 0x4f22, 0xd210, 0x420b } },
	{ SS_IS_ON, { 0xd211, 0x6022, 0xc802, 0x0029 } },
	{ SS_SETUP, { 0x4f22, 0x7ffc, 0xd282, 0x420b } },
	{ SS_ON, { 0x4f22, 0xd543, 0x6052, 0xc801 } },
	{ SS_OFF, { 0x4f22, 0xd138, 0x6012, 0xc801 } },
	{ SS_RESEND, { 0x2fa6, 0x2fb6, 0x2fc6, 0x2fd6 } },
	{ SS_ROW, { 0x2fe6, 0x4f22, 0x7fec, 0x1f73 } },
	{ SS_T_OFF, { 0x4f22, 0x7ffc, 0x0402, 0x2f42 } },
	{ SS_T_ON, { 0x4f22, 0x7ff8, 0xd191, 0x410b } },
	{ SS_DET_ON, { 0x4f22, 0xd280, 0x420b, 0xe400 } },
	{ SS_PEN, { 0x2fe6, 0x4f22, 0xbf6d, 0xee01 } },
	{ SS_DET_OFF, { 0x4f22, 0xd272, 0x420b, 0xe400 } },
	{ SS_ADC_OFF, { 0x7ffc, 0x0402, 0x2f42, 0xe210 } },
	{ SS_ADC_SET, { 0x2fe6, 0x4f22, 0xd64d, 0x6261 } },
	{ SS_ADC_GET, { 0xd62a, 0x6261, 0x602d, 0xe5fa } },
	{ SS_ADC_OK, { 0x2fe6, 0x4f22, 0x7ffc, 0x2f42 } },
	{ SS_ADC_XY, { 0x7ffc, 0x2f42, 0x8551, 0x600d } },
};

static int ss_call(u32 at) { return SS_FN(at, int (*)(void))(); }

static int ss_open(subscr *s)
{
	int i;
	for (i = 0; i < (int)(sizeof ss_sig / sizeof ss_sig[0]); i++) {
		const volatile u16 *p = (const volatile u16 *)ss_sig[i].at;
		if (p[0] != ss_sig[i].w[0] || p[1] != ss_sig[i].w[1] || p[2] != ss_sig[i].w[2] || p[3] != ss_sig[i].w[3]) return 0;
	}
	if (!(ss_call(SS_MODEL) & 0x40)) return 0;
	s->was_on = ss_call(SS_INITED) && ss_call(SS_IS_ON);
	if (!ss_call(SS_INITED)) SS_FN(SS_SETUP, void (*)(int))(4);
	if (!s->was_on) ss_call(SS_ON);
	s->touch_was_on = *SS_T_FLAG;
	if (s->touch_was_on) ss_call(SS_T_OFF);        /* its interrupt handler would use the ADC at the same time as ss_touch() */
	return 1;
}

static void ss_close(subscr *s)
{
	ss_call(SS_RESEND);
	if (!s->was_on) ss_call(SS_OFF);
	if (s->touch_was_on) ss_call(SS_T_ON);
}

/* The controller holds 244 x 99 pixels; the glass shows 240 x 96 of them from (2, 1), the same offset the OS uses. */
static void ss_line(int x, int y, int w, const u16 *px)
{
	SS_FN(SS_ROW, void (*)(int, int, int, const u16 *))(x + 2, y + 1, w, px);
}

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
	for (n = 0; s[n] && x + n * 8 + 8 <= SS_W; n++) ;
	if (!n) return;
	for (r = 0; r < 12; r++) {
		for (i = 0; i < n; i++) {
			char ch = s[i]; u8 g = font8x12[((ch < 0x20 || ch > 0x7e) ? 0 : ch - 0x20) * 12 + r];
			for (b = 0; b < 8; b++) row[i * 8 + b] = (g & (0x80 >> b)) ? fg : bg;
		}
		ss_line(x, y + r, n * 8, row);
	}
}

/* ---------- touch ---------- */
static int ss_pen(void)
{
	int r;
	ss_call(SS_DET_ON); r = ss_call(SS_PEN); ss_call(SS_DET_OFF);
	return r;
}
/* one reading of the panel, raw 0-1023 each way; 0 if it isn't usable. Same calls, same order as the OS's driver, but we
 * start the scan without its interrupt and wait for it ourselves */
static int ss_raw(u16 *xy)
{
	u16 v[4]; u32 t;
	ss_call(SS_ADC_OFF);
	ss_call(SS_ADC_SET);
	*SS_ADCCSR |= 0x2000;
	for (t = 0; (*SS_ADCCSR & 0x2000) && t < 0x20000; t++) ;
	if (*SS_ADCCSR & 0x2000) { ss_call(SS_ADC_OFF); return 0; }
	SS_FN(SS_ADC_GET, void (*)(u16 *))(v);
	if (!SS_FN(SS_ADC_OK, int (*)(u16 *))(v)) return 0;
	SS_FN(SS_ADC_XY, void (*)(u16 *, u16 *))(xy, v);
	return 1;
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
