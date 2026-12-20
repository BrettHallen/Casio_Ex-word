/*
 * WTEST: SDBOOT program (XD-A4800). Checks whether the OS file API can write to internal storage (\\data0).
 * Touches NO existing file: creates \\data0\cj136\hbtest.tmp, writes 64 bytes, reads them back, deletes it.
 * Result on screen and in \\crd0\WTEST.TXT.
 */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void line(cur *c, int fd, const char *s, u32 v)
{
	char b[9]; int i;
	for (i = 0; i < 8; i++) b[i] = "0123456789ABCDEF"[(v >> (28 - 4 * i)) & 15];
	b[8] = 0;
	puts_(c, s, 0xffff); puts_(c, b, 0x07ff); nl(c);
	if (fd >= 0) { sys_write(fd, s, slen(s)); sys_write(fd, b, 8); sys_write(fd, "\r\n", 2); }
}

int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	const char *tp = "\\\\data0\\cj136\\hbtest.tmp", *lp = "\\\\crd0\\WTEST.TXT";
	unsigned char w[64], r[64];
	cur cc; int lf, fd, rc, i, ok = 0;
	(void)os_arg; (void)dispatcher;
	fill(0, 0, 528, 320, 0); cc.x = cc.y = 0;
	puts_(&cc, "WTEST - can we write to \\\\data0 ?", 0xffe0); nl(&cc); nl(&cc);
	sys_delete(lp); sys_create(lp, 1); lf = sys_open(lp, 2);
	for (i = 0; i < 64; i++) w[i] = (unsigned char)(i * 7 + 3), r[i] = 0;
	rc = sys_create(tp, 1);               line(&cc, lf, "create   ", (u32)rc);
	fd = sys_open(tp, 2);                 line(&cc, lf, "open(w)  ", (u32)fd);
	if (fd >= 0) { rc = sys_write(fd, w, 64); line(&cc, lf, "write    ", (u32)rc); rc = sys_close(fd); line(&cc, lf, "close    ", (u32)rc); }
	fd = sys_open(tp, 1);                 line(&cc, lf, "open(r)  ", (u32)fd);
	if (fd >= 0) {
		rc = sys_read(fd, r, 64); line(&cc, lf, "read     ", (u32)rc); sys_close(fd);
		ok = rc == 64; for (i = 0; i < 64; i++) if (r[i] != w[i]) ok = 0;
	}
	rc = sys_delete(tp);                  line(&cc, lf, "delete   ", (u32)rc);
	fd = sys_open(tp, 1);                 line(&cc, lf, "gone?    ", (u32)fd);
	if (fd >= 0) sys_close(fd);
	nl(&cc);
	puts_(&cc, ok ? "RESULT: \\\\data0 IS WRITABLE" : "RESULT: no write to \\\\data0", ok ? 0x07e0 : 0xf800); nl(&cc);
	if (lf >= 0) { const char *m = ok ? "RESULT WRITABLE\r\n" : "RESULT NOT WRITABLE\r\n"; sys_write(lf, m, slen(m)); sys_close(lf); }
	puts_(&cc, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0);
	wait_key(60);
	return -2;
}
