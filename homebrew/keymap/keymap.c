/*
 * KEYMAP - records where each key is on this EX-word and saves it for the other homebrew programs.
 * An SDBOOT program: KEYMAP.BIN goes in \HOMEBREW\ on the card. Run it once per card, and again if the card moves to a
 * different model. The only thing it writes is \\crd0\HOMEBREW\KEYMAP.DAT, and only when you choose to save (see keymap.h).
 */
#ifdef HOST
#include "../exzim/tests/host.h"
#else
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
#define POLL_DELAY(n) do { u32 d_; for (d_ = 0; d_ < (n); d_++) __asm__ volatile ("nop"); } while (0)
#endif
#include "keymap.h"
#include "../sdload/oswake.h"

#define IDLE   120             /* seconds without a key before it leaves without saving */
#define C_DONE 0xb7f6          /* mapped key: pale green */

/* the order it asks in: ENTER and DELETE first, because they then work as "skip" and "back"; the rest as they sit on the unit */
static const u8 order[] = {
	K_ENTER, K_DEL,
	'Q'-'A', 'W'-'A', 'E'-'A', 'R'-'A', 'T'-'A', 'Y'-'A', 'U'-'A', 'I'-'A', 'O'-'A', 'P'-'A',
	'A'-'A', 'S'-'A', 'D'-'A', 'F'-'A', 'G'-'A', 'H'-'A', 'J'-'A', 'K'-'A', 'L'-'A',
	'Z'-'A', 'X'-'A', 'C'-'A', 'V'-'A', 'B'-'A', 'N'-'A', 'M'-'A',
	K_SPACE, K_SHIFT, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_AUDIO, K_BACK, K_PGUP, K_PGDN, K_LUP, K_LDOWN, K_LLEFT, K_LRIGHT
};
#define NORDER ((int)sizeof order)

/* label on the drawing (max 5 characters) and where to find the key; index = K_ code - 26 */
static const struct { char label[6]; char where[53]; } info[] = {
	{ "SPACE", "[- &], right of M. Or any spare key you prefer" },
	{ "DEL",   "SAKUJO, at the right end of the Z row" },
	{ "ENTER", "YAKU/KETTEI, the big round key" },
	{ "SHIFT", "left of Z" },
	{ "UP",    "cursor up, right-hand set if there are two" },
	{ "DOWN",  "cursor down, right-hand set" },
	{ "",      "" },
	{ "LEFT",  "cursor left, right-hand set" },
	{ "RIGHT", "cursor right, right-hand set" },
	{ "PG UP", "the double up arrow" },
	{ "PG DN", "the double down arrow" },
	{ "BACK",  "MODORU/LIST" },
	{ "AUDIO", "the speaker key, between cursor left and up" },
	{ "L UP",  "up, on the round pad around the LEFT speaker" },
	{ "L DN",  "down, around the LEFT speaker" },
	{ "L LFT", "left, around the LEFT speaker" },
	{ "L RGT", "right, around the LEFT speaker" }
};

/* where the keys from K_ENTER on go in the two rows under the letters: row * 16 + column; index = K_ code - 28 */
static const u8 place[] = { 0x09, 0, 0x07, 0x17, 0, 0x16, 0x18, 0x04, 0x14, 0x19, 0x06, 0x01, 0x11, 0x10, 0x12 };

typedef struct { u16 ign[6], prev[6]; u8 map[KM_SIZE]; } state;

/* ---------- screen ---------- */
static void text(int x, int y, const char *s, u16 fg, u16 bg)
{
	int r, b;
	for (; *s; s++, x += 8) {
		const u8 *g = &font8x12[(*s - 0x20) * 12];
		win((u16)x, (u16)y, 8, 12);
		for (r = 0; r < 12; r++) for (b = 7; b >= 0; b--) lw((g[r] >> b) & 1 ? fg : bg);
	}
}
static void line(int y, const char *s, u16 fg) { fill(0, (u16)y, 528, 12, C_BG); text(16, y, s, fg, C_BG); }
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static const char *label(int k, char *b) { if (k >= 26) return info[k - 26].label; b[0] = (char)('A' + k); b[1] = 0; return b; }

/* one key of the drawing. i = its place in order[] */
static void draw_key(const state *s, int i, int now)
{
	int x, y, w = 46, k = order[i]; char b[2]; const char *t = label(k, b);
	u16 bg = now ? C_HI : s->map[k] != KM_NONE ? C_DONE : C_BG, fg = now ? C_BG : C_FG;
	if (i >= 2 && i < 12)       { x = 16 + (i - 2) * 50;  y = 56; }
	else if (i >= 12 && i < 21) { x = 32 + (i - 12) * 50; y = 82; }
	else if (i >= 21 && i < 28) { x = 66 + (i - 21) * 50; y = 108; }
	else if (k == K_SPACE)      { x = 416; y = 108; }
	else if (k == K_DEL)        { x = 466; y = 108; }
	else if (k == K_SHIFT)      { x = 16;  y = 108; }
	else                        { x = 16 + (place[k - 28] & 15) * 50; y = 136 + (place[k - 28] >> 4) * 24; }
	fill((u16)x, (u16)y, (u16)w, 22, C_DIM);
	fill((u16)(x + 1), (u16)(y + 1), (u16)(w - 2), 20, bg);
	text(x + (w - slen(t) * 8) / 2, y + 5, t, fg, bg);
}

/* ---------- keys ---------- */
/* Waits for one key to be pressed and let go. Returns word * 16 + bit, or -1 after IDLE seconds. With `pad`, a touch on the
 * touch pad counts too (KM_TOUCH). Bits already set at the start (s->ign) don't count until they have read 0 once. */
static int raw_key(state *s, int pad)
{
	int w, b, t = 0, held = 1; u8 last = *RSEC;
	os_wake();
	for (;;) {
		if (*RSEC != last) {
			last = *RSEC;
			if (++t > IDLE) return -1;
			if (t % 16 == 0) os_wake();                       /* stay bright while waiting for an answer */
		}
		if (pad) {
			int now = os_touch();
			if (now && !held) {
				os_wake();
				for (t = 0; t < 3 && os_touch(); ) if (*RSEC != last) { last = *RSEC; t++; }
				return KM_TOUCH;
			}
			held = now;
		}
		for (w = 0; w < 6; w++) {
			u16 v = KEYSC[w], fresh;
			s->ign[w] &= v; v &= (u16)~s->ign[w];
			fresh = v & (u16)~s->prev[w];
			s->prev[w] = v;
			if (!fresh) continue;
			for (b = 0; !((fresh >> b) & 1); b++) ;
			os_wake();
			POLL_DELAY(0x20000);                              /* contact bounce */
			for (t = 0; t < 3 && ((KEYSC[w] >> b) & 1); ) if (*RSEC != last) { last = *RSEC; t++; }
			POLL_DELAY(0x20000);
			for (t = 0; t < 6; t++) { v = KEYSC[t]; s->ign[t] = v; s->prev[t] = 0; }   /* still held: ignore until released */
			return w * 16 + b;
		}
	}
}

static int save(const u8 *map)
{
	u8 chk[KM_SIZE]; int fd, i, n;
	sys_delete(KM_FILE);
	if (sys_create(KM_FILE, 1) < 0) return 0;
	fd = sys_open(KM_FILE, 2);
	if (fd < 0) return 0;
	n = sys_write(fd, map, KM_SIZE);
	sys_close(fd);
	if (n != KM_SIZE || !keymap_load(KM_FILE, chk)) return 0;
	for (i = 0; i < KM_SIZE; i++) if (chk[i] != map[i]) return 0;
	return 1;
}

int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	state s; int i, k, c; char b[2];
	(void)os_arg; (void)dispatcher;
	fill(0, 0, 528, 320, C_BG);
	fill(0, 0, 528, 20, C_SEL);
	text(16, 4, "KEYMAP - teach the homebrew programs this keyboard", C_FG, C_SEL);
	line(30, keymap_load(KM_FILE, s.map) ? "This card already has a key map. Saving a new one replaces it."
	                                     : "Press each key when asked. You only do this once per card.", C_DIM);
	line(284, "Nothing is saved until the end. To give up, wait 2 minutes.", C_DIM);
	for (i = 0; i < KM_SIZE; i++) s.map[i] = KM_NONE;
	s.map[K_MAGIC] = 'K';
	for (i = 0; i < NORDER; i++) draw_key(&s, i, 0);
	POLL_DELAY(0x100000);
	for (i = 0; i < 6; i++) { s.ign[i] = KEYSC[i]; s.prev[i] = 0; }

	i = 0;
	for (;;) {
		if (i < NORDER) {
			k = order[i];
			draw_key(&s, i, 1);
			line(190, "Press", C_FG);
			text(64, 190, label(k, b), C_HI, C_BG);
			if (k >= 26) text(112, 190, k == K_SPACE && os_has_touch() ? "tap the touch pad, or any spare key like [- &]"
			                                                           : info[k - 26].where, C_FG, C_BG);
			line(250, i == 0 ? "" : i == 1 ? "ENTER = skip a key you don't have" : "ENTER = skip this key    DEL = back one key", C_DIM);
		} else {
			line(190, "Done. Save this key map?", C_FG);
			line(250, "ENTER = save   DEL = back one key   BACK = leave without saving", C_DIM);
		}
		c = raw_key(&s, i < NORDER && order[i] == K_SPACE);
		if (c < 0) return -2;
		line(214, "", C_FG);
		if (i < NORDER) s.map[order[i]] = KM_NONE;
		k = keymap_find(s.map, c);
		if (i == NORDER) {
			if (k == K_ENTER) break;
			if (k == K_BACK) return -2;
			if (k != K_DEL) continue;
		}
		if (k == K_DEL) {
			if (i > 2) { if (i < NORDER) draw_key(&s, i, 0); i--; s.map[order[i]] = KM_NONE; }
			continue;
		}
		if (k >= 0 && k != K_ENTER) {
			line(214, "That key is already", C_ERR);
			text(176, 214, label(k, b), C_ERR, C_BG);
			continue;
		}
		if (k < 0) s.map[order[i]] = (u8)c;       /* k == K_ENTER: skipped */
		draw_key(&s, i, 0);
		i++;
	}
	if (save(s.map)) line(190, "Saved. Every program that uses the key map will find it.", C_OK);
	else line(190, "Couldn't write HOMEBREW\\KEYMAP.DAT on the card. Not saved.", C_ERR);
	line(250, "Press any key to go back to the launcher.", C_DIM);
	line(284, "", C_DIM);
	raw_key(&s, 0);
	return -2;
}
