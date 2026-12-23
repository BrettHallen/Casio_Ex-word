/* The shared key map: KEYMAP.BIN writes it, any homebrew program can read it. Include after lcd.h and the sys_* prototypes.
 *
 * File \\crd0\HOMEBREW\KEYMAP.DAT, one byte per key at the offsets below: KEYSC word * 16 + bit, KM_TOUCH = the touch pad
 * (only offered for the space key, read it with os_touch() from ../sdload/oswake.h), or 0xff = not mapped.
 * Byte 32 is always 'K'. Bytes 0-32 are the same as EXZIM's first ZKEYS.DAT, so those files still load.
 * New keys go at the end: keymap_load() accepts a shorter file and leaves the missing keys at 0xff.
 */
enum {
	K_A = 0,                       /* 0-25 = the letters A-Z */
	K_SPACE = 26, K_DEL, K_ENTER, K_SHIFT, K_UP, K_DOWN,
	K_MAGIC,                       /* 32: not a key */
	K_LEFT, K_RIGHT, K_PGUP, K_PGDN, K_BACK,
	K_AUDIO,                       /* 38: the speaker key */
	K_LUP, K_LDOWN, K_LLEFT, K_LRIGHT,     /* second set of cursor keys, around the left speaker */
	KM_SIZE
};
#define KM_FILE "\\\\crd0\\HOMEBREW\\KEYMAP.DAT"
#define KM_NONE 0xff
#define KM_TOUCH 0x60          /* first code after the 6 KEYSC words */

/* fills map[KM_SIZE]; returns 1 if the file is a key map */
static int keymap_load(const char *path, u8 *map)
{
	int fd, i, n;
	for (i = 0; i < KM_SIZE; i++) map[i] = KM_NONE;
	fd = sys_open(path, 1);
	if (fd < 0) return 0;
	n = sys_read(fd, map, KM_SIZE);
	sys_close(fd);
	return n > K_MAGIC && map[K_MAGIC] == 'K';
}
/* the K_ code for a scan code (word * 16 + bit), or -1 */
static int keymap_find(const u8 *map, int scan)
{
	int i;
	for (i = 0; i < KM_SIZE; i++) if (i != K_MAGIC && map[i] == scan) return i;
	return -1;
}
/* treats the left cursor keys as the normal ones, for programs that don't need to tell them apart */
static int keymap_fold(int k)
{
	return k == K_LUP ? K_UP : k == K_LDOWN ? K_DOWN : k == K_LLEFT ? K_LEFT : k == K_LRIGHT ? K_RIGHT : k;
}
