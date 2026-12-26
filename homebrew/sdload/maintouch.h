/* The touch layer of the main screen of the XD-N4800 (OS "C468"). Include after lcd.h and oswake.h. No copies: use this file by its path.
 *
 *   mt_open()          1 if there is one. Takes it over from the OS
 *   mt_read(&x, &y)    call it about 64 times a second: 0 = no pen, 1 = pen at pixel x, y, -1 = pen down but no steady position (yet)
 *   mt_close()         gives it back
 *   mt_why             after mt_open: 0 = fine, 1 = not this OS, 2 = the unit has no touch layer, 3 = never calibrated. For test screens
 *   mt_id              the number the chip gives itself: 0x0249 on a real XD-N4800, 0 or 0xffff if it doesn't answer
 *   mt_before[]        its registers 0 to 15 as mt_open found them, for test screens
 *   mt_raw_x, mt_raw_y the last thing the chip said, and mt_reads how often it did
 *
 * With subscr.h (the small panel) too: ss_open() first and ss_close() last, because both switch the OS's touch driver off and on.
 *
 * How it works: the touch chip hangs on the I2C bus (address 0x80) and pulls a port line low while it has a position. The OS's functions do all
 * the talking. A test in the ROM (0x80087186) reads the panel without interrupts in the same way: chip on, look at the line, read 14 bytes.
 * The pin of that line has to be switched from interrupt to input first (MT_PIN), as the OS does everywhere before it looks. (From
 * reading the ROM: the only XD-N4800 this was tried on has a main screen that doesn't react to touches in Casio's own programs either, so none of
 * this is confirmed on a real unit yet.)
 * Before that the chip is set up from the beginning, with the same two calls as in the OS when the unit wakes up (0x8005a7c6) and in that test.
 * The chip lets go of the line each time its position has been read and pulls it again within 6 milliseconds (the OS counts on that), when the next one is ready, for as
 * long as the pen is down. So a line that is up says nothing by itself: only a few looks in a row without it mean that the pen is gone.
 * Two of the 16-bit words are what we need: the first is y, the second x, 12 bits each, from the top bit down. Four numbers at
 * 0x8C000054, from the calibration in the OS's settings, turn them into pixels: origin x, origin y, scale x, scale y, with
 * pixel = (raw - origin) * 256 / scale. Pixels are the LCD's; x goes on to 578, for the seven keys printed at the right (from 537). */
#define MT_CAL     ((const volatile u32 *)0x8c000054)
#define MT_OSFLAG  (*(const volatile u8 *)0x8c026d32)      /* the OS's touch driver is on */
#define MT_CALL(a) (((int (*)(int))(a))(0))
#define MT_DRV_OFF 0x80099bf0
#define MT_DRV_ON  0x80099c70
#define MT_HAS     0x8007c066                              /* what this unit has: 0x80 = a touch layer on the main screen */
#define MT_IDLE    0x8009bffa                              /* its interrupt off, chip off */
#define MT_SETUP   0x8009bfd0                              /* reset, all registers, then as MT_IDLE */
#define MT_ADJUST  0x8009d048                              /* (1): the chip measures the untouched panel. Skipped by the OS while it is pressed */
#define MT_START   0x8009cf94                              /* chip on */
#define MT_PIN     0x8009c9d6                              /* 1 = the line's pin is an input that can be read, 0 = an interrupt */
#define MT_PEN     0x8009ca2e
#define MT_REG     0x8009c0a2                              /* (0, number, &byte): reads a register of the chip */
#define MT_COMMAND 0x8009c146
#define MT_DATA    0x8009c23a

#define MT_UP      3                                       /* looks without the line before the pen counts as lifted */
#define MT_AGAIN   32                                      /* with no pen, start the chip's scan again every so many looks, in case it stopped */

static int mt_on, mt_was_on, mt_n, mt_raw_x, mt_raw_y, mt_up, mt_why, mt_reads, mt_id; static u8 mt_before[16];
static int mt_open(void)
{
	int i;
	mt_on = mt_n = mt_up = mt_reads = 0; mt_why = 1; mt_id = 0;
	if (!os_is(MT_DRV_OFF, 0x4f22, 0x7ffc, 0x0402, 0x2f42) || !os_is(MT_DRV_ON, 0x4f22, 0x7ff8, 0xd191, 0x410b) ||
	    !os_is(MT_HAS, 0x2fe6, 0x4f22, 0x7ffc, 0x9e85) || !os_is(MT_IDLE, 0x4f22, 0xd2b8, 0x420b, 0x0009) ||
	    !os_is(MT_SETUP, 0x4f22, 0xb500, 0xe400, 0xd2c2) || !os_is(MT_ADJUST, 0x4f22, 0x7ff4, 0x1f41, 0xd2a3) ||
	    !os_is(MT_START, 0x4f22, 0xbf6f, 0x0009, 0xae38) || !os_is(MT_PIN, 0x4f22, 0xd64e, 0x6043, 0x8801) ||
	    !os_is(MT_REG, 0x2f96, 0x2fc6, 0x2fd6, 0x2fe6) || !os_is(MT_PEN, 0xe400, 0x6543, 0xd63d, 0xa005) ||
	    !os_is(MT_COMMAND, 0x4f22, 0x7ff8, 0x2f42, 0x6043) || !os_is(MT_DATA, 0x2fc6, 0x2fd6, 0x2fe6, 0x4f22)) return 0;
	mt_why = 2;
	if (!(MT_CALL(MT_HAS) & 0x80)) return 0;
	mt_why = 3;
	if (!MT_CAL[2] || !MT_CAL[3]) return 0;
	mt_why = 0;
	mt_was_on = MT_OSFLAG;
	if (mt_was_on) MT_CALL(MT_DRV_OFF);
	for (i = 0; i < 16; i++) ((int (*)(int, int, u8 *))MT_REG)(0, i, &mt_before[i]);
	mt_id = mt_before[14] << 8 | mt_before[15];
	MT_CALL(MT_SETUP);
	((int (*)(int))MT_ADJUST)(1);
	MT_CALL(MT_IDLE);
	MT_CALL(MT_START);
	((int (*)(int))MT_PIN)(1);
	return mt_on = 1;
}
static void mt_close(void)
{
	if (!mt_on) return;
	mt_on = 0;
	MT_CALL(MT_IDLE);                                       /* makes the pin an interrupt again, too */
	if (mt_was_on) MT_CALL(MT_DRV_ON);
}
static int mt_pixel(int raw, u32 origin, u32 scale) { raw -= (int)origin; return raw < 0 ? -1 : (int)(((u32)raw << 8) / scale); }
static int mt_read(int *x, int *y)
{
	u16 d[8]; int nx, ny, dx, dy;
	if (!mt_on) return 0;
	if (!MT_CALL(MT_PEN)) {
		if (++mt_up < MT_UP) return mt_n ? -1 : 0;         /* between two positions */
		if (mt_n || mt_up >= MT_AGAIN) { ((int (*)(int))MT_COMMAND)(0x80); mt_up = MT_UP; }     /* as the OS does when the pen is lifted: watch for the next touch */
		return mt_n = 0;
	}
	mt_up = 0;
	((int (*)(int))MT_COMMAND)(0x84);
	((int (*)(u16 *))MT_DATA)(d);
	mt_reads++;
	ny = d[0] >> 4; nx = d[1] >> 4;
	dx = nx - mt_raw_x; dy = ny - mt_raw_y; mt_raw_x = nx; mt_raw_y = ny;
	if (mt_n < 3) mt_n++;
	/* the first reading is thrown away; then two in a row have to agree (the OS allows 200 here) */
	if (mt_n < 3 || dx > 100 || dx < -100 || dy > 100 || dy < -100) return -1;
	*x = mt_pixel(nx - dx / 2, MT_CAL[0], MT_CAL[2]);
	*y = mt_pixel(ny - dy / 2, MT_CAL[1], MT_CAL[3]);
	return *x >= 0 && *y >= 0 && *x < 584 && *y < 320 ? 1 : -1;
}
