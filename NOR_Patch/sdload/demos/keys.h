/* XD-A4800 key map, measured with KEYVIEW (2026-12-20). KEYSC words at 0xA44B0000, u16 each.
 * A bit leaves its idle value while the key is held (訳/決定 reads 1 when pressed). Compare against an
 * idle snapshot taken at start so polarity doesn't matter: keys_init(idle) then key_down(idle, K_UP). */
#define K_ENTER 0x0306	/* 訳/決定: word 3 bit 6 */
#define K_UP    0x030e
#define K_DOWN  0x0307
#define K_LEFT  0x030f
#define K_RIGHT 0x0407
#define K_PGUP  0x010f
#define K_PGDN  0x0207
static void keys_init(u16 *idle) { int w; for (w = 0; w < 6; w++) idle[w] = KEYSC[w]; }
static int key_down(const u16 *idle, int k) { int w = k >> 8, b = k & 15; return ((KEYSC[w] ^ idle[w]) >> b) & 1; }
