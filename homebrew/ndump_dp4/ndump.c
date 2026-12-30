/*
 * NDUMP for DATAPLUS 4 (XD-SP4850 and other L-series units): copies the unit's NOR flash to <model>_NOR.BIN, on the storage
 * the add-in is installed on, with a progress display. ../ndump is the same thing for DATAPLUS 5 and up.
 * It only reads the flash. The files it touches are the dump and <model>_LOG.TXT, both replaced if they exist.
 *
 * Differences from ../ndump:
 *  - the CPU is SH-3 class: no SH-4A instructions (build with -m3)
 *  - the screen is 480x320, 1 bit per pixel, on two panel controllers of 240 pixels each. We send rows to them the way the BIOS
 *    (0x80003956, 0x80003a82) and the OS (0x80034198) do. Don't use the BIOS's text routines from an add-in: their frame buffer
 *    at 0x8800534c overlaps variables of the running OS.
 *  - first it writes straight from flash. If that fails, or the file doesn't read back right, it starts over and copies
 *    through RAM. Every dump is read back and compared before it says "Done".
 */
#include "../sdload/font8x12.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;

int sys_create(const char *path, int attr);
int sys_delete(const char *path);
int sys_open(const char *path, int mode);
int sys_close(int fd);
int sys_get_filesize(int fd);
int sys_read(int fd, void *buf, int n);
int sys_write(int fd, const void *buf, int n);
void sys_dict_info(u32 *drv, char *id);

#define FLASH ((const u8 *)0x80000000)
#define STEP  0x10000                      /* 64 KB per write, straight from flash */
#define BUF   ((u8 *)0x74004000)           /* 16 KB: second half of the add-in's own RAM window */
#define BUFSZ 0x4000
#define COLS  60
#define PORT  (*(volatile u8 *)0xa4000124)
#define ADDR(half) (*(volatile u16 *)((half) ? 0xb5000000 : 0xb4000000))
#define DATA(half) (*(volatile u8 *)((half) ? 0xb5008000 : 0xb4008000))
#define ROWS  (*(volatile u8 *)0xa4000120) /* key rows, 0 = pressed */
#define RSEC  (*(volatile u8 *)0xfffffec2) /* SH-3 clock chip, seconds in BCD */

struct r_hdr { char sig[12]; char model[4]; u32 magic; u32 nor_size; };
struct log { int n; char t[900]; };

static void set_addr(int half, u32 a)
{
	PORT &= 0xfd;
	ADDR(half) = (u16)((a & 0xff) << 8 | (a >> 8 & 0xff));
	PORT |= 2;
}
/* one pixel row, 60 bytes, 1 = black. The first byte is sent twice, then a last 0, exactly as the BIOS does it. */
static void pixrow(int y, const u8 *p)
{
	int h, i;
	for (h = 0; h < 2; h++, p += 30) {
		set_addr(h, (u32)y * 30); DATA(h) = p[0];
		set_addr(h, (u32)y * 30);
		for (i = 0; i < 30; i++) DATA(h) = p[i];
		DATA(h) = 0;
	}
}
static void text(int row, const char *s)
{
	u8 b[COLS]; const u8 *g; int r, i, n; char c;
	for (n = 0; n < COLS && s[n]; n++) ;
	for (r = 0; r < 12; r++) {
		for (i = 0; i < COLS; i++) {
			c = i < n ? s[i] : ' ';
			g = &font8x12[((c < 0x20 || c > 0x7e) ? 0 : c - 0x20) * 12];
			b[i] = g[r];
		}
		pixrow(4 + row * 12 + r, b);
	}
}
static void bar(u32 done, u32 total)             /* 56 cells of 8 pixels */
{
	u8 b[COLS]; int y, i, w = (int)((done >> 10) * 56 / (total >> 10));
	for (y = 0; y < 20; y++) {
		for (i = 0; i < COLS; i++) b[i] = 0;
		for (i = 0; i < 56; i++) b[2 + i] = (y == 0 || y == 19 || i < w) ? 0xff : 0;
		if (!(b[2] & 0x80)) b[2] |= 0x80;
		b[57] |= 1;
		pixrow(120 + y, b);
	}
}
static void clear(void) { u8 b[COLS]; int i; for (i = 0; i < COLS; i++) b[i] = 0; for (i = 0; i < 320; i++) pixrow(i, b); }

static char *ps(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *pn(char *p, int v)
{
	char t[11]; int n = 0; u32 u = v < 0 ? 0u - (u32)v : (u32)v;
	if (v < 0) *p++ = '-';
	do t[n++] = (char)('0' + u % 10); while (u /= 10);
	while (n) *p++ = t[--n];
	*p = 0; return p;
}
/* a screen row that also goes into the log */
static void say(struct log *L, int row, const char *s)
{
	text(row, s);
	while (*s && L->n < (int)sizeof L->t - 2) L->t[L->n++] = *s++;
	if (L->n < (int)sizeof L->t - 2) { L->t[L->n++] = '\r'; L->t[L->n++] = '\n'; }
}
static void progress(const char *what, u32 done, u32 total)
{
	char s[COLS + 1], *p = ps(s, what);
	p = pn(p, (int)((done >> 10) * 100 / (total >> 10))); p = ps(p, "%   ");
	p = pn(p, (int)(done >> 10)); p = ps(p, " of "); p = pn(p, (int)(total >> 10)); ps(p, " KB");
	text(8, s); bar(done, total);
}
static void result(struct log *L, int row, const char *what, int code, u32 at)
{
	char s[COLS + 1], *p = ps(s, what);
	p = pn(p, code); p = ps(p, " at byte "); pn(p, (int)at);
	say(L, row, s);
}

/* one attempt: write the file, then read it back and compare. 0 = good */
static int attempt(struct log *L, const char *path, u32 size, int viaram, int row)
{
	int fd, r, i, step = viaram ? BUFSZ : STEP; u32 done;
	const u8 *src;
	r = sys_delete(path); (void)r;
	r = sys_create(path, 1);
	if (r != 0) { result(L, row, "Create failed, code ", r, 0); return -1; }
	fd = sys_open(path, 3);
	if (fd <= 0) { result(L, row, "Open failed, code ", fd, 0); return -1; }
	for (done = 0; done < size; done += (u32)step) {
		if ((done & 0xffff) == 0) progress("Writing    ", done, size);
		src = FLASH + done;
		if (viaram) { for (i = 0; i < BUFSZ; i += 4) *(u32 *)(BUF + i) = *(const u32 *)(src + i); src = BUF; }
		r = sys_write(fd, src, step);
		if (r != step) { result(L, row, "Write returned ", r, done); sys_close(fd); return -1; }
	}
	progress("Writing    ", size, size);
	r = sys_close(fd);
	if (r < 0) { result(L, row, "Close failed, code ", r, size); return -1; }

	fd = sys_open(path, 1);
	if (fd <= 0) { result(L, row, "Reopen failed, code ", fd, 0); return -1; }
	r = sys_get_filesize(fd);
	if (r != (int)size) { result(L, row, "Wrong file size: ", r, 0); sys_close(fd); return -1; }
	for (done = 0; done < size; done += BUFSZ) {
		if ((done & 0xffff) == 0) progress("Checking   ", done, size);
		r = sys_read(fd, BUF, BUFSZ);
		if (r != BUFSZ) { result(L, row, "Read returned ", r, done); sys_close(fd); return -1; }
		for (i = 0; i < BUFSZ; i += 4)
			if (*(volatile u32 *)(BUF + i) != *(const volatile u32 *)(FLASH + done + i)) {
				result(L, row, "Doesn't match the flash: read ", (int)*(volatile u32 *)(BUF + i), done + (u32)i); sys_close(fd); return -1;
			}
	}
	progress("Checking   ", size, size);
	sys_close(fd);
	return 0;
}

/* Until any key is pressed and let go, or 5 minutes, like ../ndump. Between its own scans the OS leaves every key column driven
 * and the row port then reads 0xff until a key goes down (OS 0x80051278 on L831), so reading the port is enough. Waiting for the
 * release keeps the OS from acting on the same press when we return. */
static void any_key(void)
{
	u8 idle, last; int t = 0, same = 0; u32 n;
	for (n = 0; n < 0x100000 && ROWS != 0xff; n++) ;       /* let go of any key still held */
	idle = ROWS; last = RSEC;
	for (n = 0; n < 600000000u && t < 300 && same < 1000; n++) {
		same = ROWS != idle ? same + 1 : 0;
		if (RSEC != last) { last = RSEC; t++; }
	}
	for (n = same = 0; n < 0x2000000 && same < 100000; n++) same = ROWS == idle ? same + 1 : 0;
}

int ndump_main(u32 *r4)
{
	const struct r_hdr *h = (const struct r_hdr *)0x8000ff80;
	const char *want = "CASIODICS03R"; char path[32], logp[32], id[32], s[COLS + 1], *p;
	struct log L; u32 drv = 0, size; int i, fd, ok = 0;

	if (((u32)r4 & 3) == 0 && (u32)r4 >= 0x88000000 && (u32)r4 < 0x8c000000 && r4[0] == 1) return -1;   /* the OS's exit call */
	for (i = 0; i < 12 && h->sig[i] == want[i]; i++) ;
	if (i < 12) return -2;                      /* not a DATAPLUS 4 unit: don't touch its screen */
	L.n = 0;
	clear();
	say(&L, 0, "NDUMP v1.5 for DATAPLUS 4 - NOR flash dump");
	size = h->nor_size;
	if (size < 0x100000 || size > 0x2000000 || (size & (STEP - 1))) { say(&L, 16, "FAILED: the flash size in the header makes no sense."); text(22, "Press any key to leave."); any_key(); return -2; }
	sys_dict_info(&drv, id);
	p = ps(path, drv ? "\\\\crd0\\" : "\\\\drv0\\");
	for (i = 0; i < 4; i++) *p++ = h->model[i];
	ps(p, "_NOR.BIN");
	for (i = 0; i < 11; i++) logp[i] = path[i];
	ps(logp + 11, "_LOG.TXT");
	ps(ps(s, "File: "), path); say(&L, 2, s);
	p = pn(ps(s, "Size: "), (int)size); ps(p, " bytes"); say(&L, 3, s);
	text(5, "Working. This can take several minutes.");
	text(6, "Please don't press any keys until it says Done or FAILED.");

	ok = attempt(&L, path, size, 0, 16) == 0;
	if (!ok) {
		say(&L, 17, "Trying again, copying through RAM.");
		ok = attempt(&L, path, size, 1, 18) == 0;
		if (!ok) sys_delete(path);
	}
	say(&L, 20, ok ? "Done. The file was read back and matches the flash." : "FAILED. The incomplete file was deleted.");
	sys_delete(logp);
	if (sys_create(logp, 1) == 0 && (fd = sys_open(logp, 3)) > 0) {
		for (i = 0; i < L.n; i++) BUF[i] = (u8)L.t[i];
		sys_write(fd, BUF, L.n); sys_close(fd);
	}
	text(5, ""); text(6, "");
	text(22, "Press any key to leave.");
	any_key();
	return -2;
}
