/* MEMDUMP: read-only. Copies a span of the device's RAM to \\crd0\MEMDUMP.BIN so it can be searched offline
 * (looking for where the owner-name 4-digit password is stored). Dumps 0x8C000000..0x8C100000 (1 MB).
 * Writes only to the SD card; reads RAM only. */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_write(int, const void *, int);
int sys_create(const char *, int); int sys_delete(const char *);
#define START 0x8C000000u
#define END   0x8C100000u
#define STEP  0x2000u
int entry(u32 *a, u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a, u32 d)
{
	const char *outp = "\\\\crd0\\MEMDUMP.BIN";
	cur cc; int fd, r; u32 addr; cur *c = &cc; (void)a; (void)d;
	fill(0, 0, 528, 320, 0); cc.x = cc.y = 0;
	puts_(c, "MEMDUMP - RAM 0x8C000000..0x8C100000 -> card", 0xffe0); nl(c); nl(c);
	sys_delete(outp); r = sys_create(outp, 1); fd = sys_open(outp, 2);
	if (fd < 0) { puts_(c, "create ", 0xf800); hex(c, (u32)r); puts_(c, " open ", 0xf800); hex(c, (u32)fd); nl(c); goto done; }
	for (addr = START; addr < END; addr += STEP) {
		r = sys_write(fd, (const void *)addr, (int)STEP);
		if (r != (int)STEP) { puts_(c, "write short at ", 0xf800); hex(c, addr); puts_(c, " = ", 0xf800); hex(c, (u32)r); nl(c); break; }
		if ((addr & 0x1FFFF) == 0) { puts_(c, "at ", 0xffff); hex(c, addr); nl(c); if (c->y > 24) { fill(0, 24, 528, 296, 0); c->y = 2; } }
	}
	sys_close(fd);
	nl(c); puts_(c, "Done: \\\\crd0\\MEMDUMP.BIN (1 MB)", 0x07e0); nl(c);
done:
	puts_(c, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0); wait_key(60); return -2;
}
