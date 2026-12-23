/* Brighten the screen on every fresh keypress: os_wake() from ../oswake.h (addresses and guards are there), plus the key
 * polling the demos use. Needs keys.h (keys_init). */
#include "../oswake.h"
typedef struct { u16 idle[6]; int down; } waker;
static void waker_init(waker *k) { keys_init(k->idle); k->down = 0; }
/* call often: wakes the OS once per fresh keypress (any key) */
static void waker_poll(waker *k)
{
	int w; u16 d = 0;
	for (w = 0; w < 6; w++) d |= KEYSC[w] ^ k->idle[w];
	if (d && !k->down) os_wake();
	k->down = d != 0;
}
