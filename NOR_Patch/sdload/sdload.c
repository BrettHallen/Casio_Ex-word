/*
 * SDLOAD v1: plugin that loads a program from the SD card and runs it.
 * Sits in the cj136m slot (類語例解辞典). On launch it opens \\crd0\SDBOOT.BIN with
 * the OS's own file calls, copies it into the plugin RAM window at 0x74000800
 * (max 0x7800 bytes = 30 KB), and calls it as
 *     int entry(u32 *os_arg, u32 syscall_dispatcher)
 * The program's return value goes back to the OS (-2 = clean exit).
 * SDBOOT.BIN format: 16-byte header "EXWSDBOOT1\0\0\0\0\0\0", then code linked at 0x74000810 (entry).
 */
#include "lcd.h"
int sys_open(const char *path, int mode);
int sys_close(int fd);
int sys_get_filesize(int fd);
int sys_read(int fd, void *buf, int n);
#define LOAD_ADDR 0x74000800u
#define LOAD_MAX  0x7800
#ifndef SLOT_LABEL
#define SLOT_LABEL "cj136m slot"   /* add-in build: -DSLOT_LABEL=\"add-in\" */
#endif
static int is_ram(u32 a) { return (a & 3) == 0 && a >= 0x8c000000 && a < 0x90000000; }

int sdload_main(u32 *r4)
{
	cur cc, *C = &cc;
	volatile u8 *buf = (volatile u8 *)LOAD_ADDR;
	const char *path = "\\\\crd0\\SDBOOT.BIN";
	int fd, size, got, ret;
	if (is_ram((u32)r4) && r4[0] == 1) return -1;   /* exit phase, as in the template */

	fill(0, 0, 528, 320, 0x0000);
	C->x = C->y = 0;
	puts_(C, "SDLOAD v1  (" SLOT_LABEL ")", 0xffe0); nl(C); nl(C);
	puts_(C, "open \\\\crd0\\SDBOOT.BIN -> ", 0xffff);
	fd = sys_open(path, 1);
	hex(C, (u32)fd); nl(C);
	if (fd < 0) { puts_(C, "No card or no SDBOOT.BIN in the card root.", 0xf800); goto fail; }
	size = sys_get_filesize(fd);
	puts_(C, "size ", 0xffff); hex(C, (u32)size); nl(C);
	if (size < 0x14 || size > LOAD_MAX) { puts_(C, "Bad size (max 0x7800).", 0xf800); sys_close(fd); goto fail; }
	got = sys_read(fd, (void *)buf, size);
	sys_close(fd);
	puts_(C, "read ", 0xffff); hex(C, (u32)got); nl(C);
	if (got != size) { puts_(C, "Short read.", 0xf800); goto fail; }
	if (buf[0] != 'E' || buf[1] != 'X' || buf[2] != 'W' || buf[3] != 'S' || buf[4] != 'D' ||
	    buf[5] != 'B' || buf[6] != 'O' || buf[7] != 'O' || buf[8] != 'T' || buf[9] != '1') {
		puts_(C, "Not an SDBOOT image (header EXWSDBOOT1).", 0xf800); goto fail;
	}
	puts_(C, "Running program...", 0x07e0); nl(C);
	{
		/* SH-4A (SYNCO already runs fine here): write the D-cache back, drop stale I-cache lines */
		register u32 a __asm__("r1");
		for (a = LOAD_ADDR; a < LOAD_ADDR + (u32)size + 32; a += 32)
			__asm__ volatile (".word 0x01b3\n\t.word 0x01e3" : : "r"(a) : "memory");  /* ocbwb @r1; icbi @r1 */
		SYNCO();
	}
	ret = ((int (*)(u32 *, u32))(LOAD_ADDR + 0x10))(r4, *(volatile u32 *)0x74000000);
	return ret;
fail:
	nl(C); puts_(C, "Press YAKU/KETTEI to return (or 30 s)", 0xffff);
	wait_key(30);
	return -2;
}
