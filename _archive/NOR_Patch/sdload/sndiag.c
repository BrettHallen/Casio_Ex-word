/* SNDIAG: read-only. Reports the size of \\drv0\sys_bak\sysram.dat and the name field at offsets 0, 2048, 4096,
 * to see whether earlier writes appended to the file instead of overwriting it. Writes nothing to the unit. */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int);
int sys_get_filesize(int); int sys_seek(int, int, int);
#define SYS "\\\\drv0\\sys_bak\\sysram.dat"
static void field(cur *c, int fd, int off)
{
	unsigned char b[32]; int i, n; char s[27];
	puts_(c, "@", 0xffff); hex(c, (u32)off); puts_(c, ": ", 0xffff);
	if (sys_seek(fd, off, 0) < 0) { puts_(c, "(seek fail)", 0xf800); nl(c); return; }
	n = sys_read(fd, b, 32);
	if (n <= 0) { puts_(c, "(no data)", 0x8410); nl(c); return; }
	for (i = 0; i < 26 && i < n; i++) s[i] = (b[0x24 - 0x24 + i] >= 0x20 && b[i] <= 0x7e) ? (char)b[i] : '.';
	s[i] = 0;
	puts_(c, "\"", 0x07ff); puts_(c, s, 0x07ff); puts_(c, "\"", 0x07ff); nl(c);
}
int entry(u32 *a, u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a, u32 d)
{
	cur cc; int fd, sz; (void)a; (void)d;
	fill(0, 0, 528, 320, 0); cc.x = cc.y = 0;
	puts_(&cc, "SNDIAG - sysram.dat (read only)", 0xffe0); nl(&cc); nl(&cc);
	fd = sys_open(SYS, 1);
	if (fd < 0) { puts_(&cc, "open failed ", 0xf800); hex(&cc, (u32)fd); nl(&cc); goto done; }
	sz = sys_get_filesize(fd);
	puts_(&cc, "file size: ", 0xffff); hex(&cc, (u32)sz); nl(&cc);
	/* the name's 26-byte field starts at 0x24; read 32 bytes from 0x24, 0x824, 0x1024 */
	field(&cc, fd, 0x24);
	field(&cc, fd, 0x824);
	field(&cc, fd, 0x1024);
	sys_close(fd);
done:
	nl(&cc); puts_(&cc, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0);
	wait_key(60);
	return -2;
}
