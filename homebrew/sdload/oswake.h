/* Calls into the EX-word OS for things the hardware reads in our programs go around. Include after lcd.h. No copies: use
 * this file by its path (../sdload/oswake.h).
 *
 *   os_wake()   tell the OS a key was pressed: brightens a dimmed screen and restarts the 60 s dim countdown
 *   os_touch()  1 while the handwriting pad (or, if the OS is watching it, the main screen) is touched
 *   os_has_touch()  whether os_touch() works on this firmware
 *
 * Addresses come from the NOR dumps of the XD-A4800 (OS "C104") and the XD-N4800 ("C468"). Every call is guarded by the
 * first code words, so on any other firmware all three do nothing. To add a model, find the same functions in its dump.
 *
 * Wake: the pair the OS's own event loop calls on a keypress. The first undims (LCD command 0xB9 on the A4800, plus the pad's
 *   display on the N4800) and restarts the countdown, the second is the activity hook called right after it. They send LCD
 *   commands, so never call os_wake() in the middle of a pixel stream.
 * Touch: if the OS has touch switched on, its interrupt handler keeps `state` at 1 (pad) or 2 (main screen) while the pen is
 *   down. If not, do what the OS's own "wait until the pen is up" code does: bias the panel for pen detection, read
 *   the pen line, put it back. Reads only the pen up/down line, no coordinates. */
static int os_is(u32 addr, u16 a, u16 b, u16 c, u16 d)
{
#ifdef HOST
	(void)addr; (void)a; (void)b; (void)c; (void)d;
	return 0;
#else
	const volatile u16 *p = (const volatile u16 *)addr;
	return p[0] == a && p[1] == b && p[2] == c && p[3] == d;
#endif
}
static void os_call_if(u32 addr, u16 a, u16 b, u16 c, u16 d)
{
	if (os_is(addr, a, b, c, d)) ((void (*)(void))(__UINTPTR_TYPE__)addr)();
}
static void os_wake(void)
{
	os_call_if(0x8003fb6c, 0x4f22, 0xb99f, 0x0009, 0x2008);         /* C104 */
	os_call_if(0x8003ee4e, 0x4f22, 0xd639, 0x6060, 0xc801);
	os_call_if(0x80040898, 0x4f22, 0xb921, 0x0009, 0x2008);         /* C468 */
	os_call_if(0x8003fa80, 0x4f22, 0xd69a, 0x6060, 0xc801);
}

#ifndef HOST
#define OS_CALL(a) (((int (*)(void))(a))())
static int os_pen(u32 enabled, u32 state, u32 detect_on, u32 pen_down, u32 detect_off)
{
	int r;
	if (*(volatile u8 *)enabled) return *(volatile u32 *)state != 0;
	OS_CALL(detect_on); r = OS_CALL(pen_down); OS_CALL(detect_off);
	return r != 0;
}
static int os_fw(void)
{
	if (os_is(0x80080fac, 0x4f22, 0xd269, 0x420b, 0xe400) && os_is(0x80081018, 0x2fe6, 0x4f22, 0xbf9c, 0xee01) &&
	    os_is(0x80080fe2, 0x4f22, 0xd25b, 0x420b, 0xe400)) return 1;
	if (os_is(0x8009abc0, 0x4f22, 0xd280, 0x420b, 0xe400) && os_is(0x8009ac2c, 0x2fe6, 0x4f22, 0xbf6d, 0xee01) &&
	    os_is(0x8009abf6, 0x4f22, 0xd272, 0x420b, 0xe400)) return 2;
	return 0;
}
static int os_has_touch(void) { return os_fw() != 0; }
static int os_touch(void)
{
	switch (os_fw()) {
	case 1: return os_pen(0x8c01f686, 0x8c02303c, 0x80080fac, 0x80081018, 0x80080fe2);
	case 2: return os_pen(0x8c026d32, 0x8c02c67c, 0x8009abc0, 0x8009ac2c, 0x8009abf6);
	}
	return 0;
}
#endif
