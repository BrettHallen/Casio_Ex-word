/* Tell the OS about user activity so it brightens the screen again and restarts its dim countdown.
 * Found in the XD-A4800 C104 OS (NOR dump), the same pair its own event loop calls on a keypress:
 *   0x8003FB6C  undim: if the display is dimmed, set_brightness(user level [0x8C000064]) via LCD cmd 0xB9,
 *               clear the dimmed flag [0x8C01F578], dim countdown [0x8C01F624] = 60 s
 *   0x8003EE4E  second activity hook the OS calls right after it
 * Dimming itself is 0x8003927E (PWM 42/255, EN off), called when the 1 s tick at 0x8003FBB8 counts down to 0.
 * Each call is guarded by the first 4 code words, so on any other firmware it does nothing.
 * Needs keys.h (keys_init). */
typedef struct { u16 idle[6]; int down; } waker;
static void os_call_if(u32 addr, u16 a, u16 b, u16 c, u16 d)
{
#ifndef HOST
	const volatile u16 *p = (const volatile u16 *)addr;
	if (p[0] == a && p[1] == b && p[2] == c && p[3] == d) ((void (*)(void))addr)();
#else
	(void)addr; (void)a; (void)b; (void)c; (void)d;
#endif
}
static void os_wake(void)
{
	os_call_if(0x8003fb6c, 0x4f22, 0xb99f, 0x0009, 0x2008);
	os_call_if(0x8003ee4e, 0x4f22, 0xd639, 0x6060, 0xc801);
}
static void waker_init(waker *k) { keys_init(k->idle); k->down = 0; }
/* call often: wakes the OS once per fresh keypress (any key) */
static void waker_poll(waker *k)
{
	int w; u16 d = 0;
	for (w = 0; w < 6; w++) d |= KEYSC[w] ^ k->idle[w];
	if (d && !k->down) os_wake();
	k->down = d != 0;
}
