/* NAMESET v5: set the owner name without the on-device keyboard (which has no space key or lowercase).
 * Runs on the XD-A4800 (CY104) and XD-N4800 (CY468); refuses on any other firmware (see ossave.h). It:
 *   1) reads the new name from \\crd0\OWNER.TXT (first line, up to 26 chars; spaces allowed),
 *   2) backs up sysram.dat to \\crd0\SYSRAM.BAK and funcset.dat to \\crd0\FUNCSET.BAK (drv0 only read here),
 *   3) writes the name into both RAM copies and marks it registered, so it also works where no name was set,
 *   4) saves funcset.dat and sysram.dat with the OS's own routines, the calls the 設定 menu makes.
 * v2 wrote sysram.dat itself (never synced); v3 didn't save funcset.dat. Both reverted after a battery swap.
 * v4 was XD-A4800 only and needed a name to be set already.
 * The title (Mr./Ms.) and the password are NOT touched. */
#include "lcd.h"
#include "ossave.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
#define ORG  ((unsigned char *)0x74005800)
#define CHK  ((unsigned char *)0x74006000)
#define FORG ((unsigned char *)0x74006800)

/* copy to the SD card and verify. \\crd0 is plain FAT and a fresh create+write commits there */
static int backup(const char *p, const unsigned char *b, int sz)
{
	int fd, n, i;
	sys_delete(p);
	if (sys_create(p, 1) < 0) return 0;
	fd = sys_open(p, 2);
	if (fd < 0) return 0;
	n = sys_write(fd, b, sz);
	sys_close(fd);
	if (n != sz || rdn(p, CHK, sz) != sz) return 0;
	for (i = 0; i < sz; i++) if (CHK[i] != b[i]) return 0;
	return 1;
}

static int run(cur *c)
{
	const osfw *f = os_fw_find();
	const volatile unsigned char *rec;
	unsigned char name[NLEN]; const char *def = "Clueless Engineer"; int i, k, fd, len;

	if (!f) return fail(c, "Unknown firmware (not CY104 / CY468). Nothing changed.");
	rec = OS_REC(f); len = (int)f->len;
	puts_(c, f->name, 0x8410); nl(c);
	show(c, "Current (menu): ", rec + REC_NAME, reg_flag(rec) == 1);

	/* new name from OWNER.TXT (spaces kept), else default */
	for (i = 0; i < NLEN; i++) name[i] = ' ';
	fd = sys_open("\\\\crd0\\OWNER.TXT", 1);
	if (fd >= 0) {
		char t[NLEN];
		k = sys_read(fd, t, NLEN); sys_close(fd);
		for (i = 0; i < k && t[i] != '\r' && t[i] != '\n'; i++) name[i] = (t[i] >= 0x20 && t[i] <= 0x7e) ? t[i] : ' ';
	} else for (i = 0; def[i] && i < NLEN; i++) name[i] = def[i];
	for (i = 0; i < NLEN && name[i] == ' '; i++) ;
	if (i == NLEN) return fail(c, "The first line of OWNER.TXT is empty. Nothing changed.");

	/* (1) check and back up both files before anything changes */
	if (rdn(SYS, ORG, OS_SYSRAM_LEN) != OS_SYSRAM_LEN || !sysram_ok(ORG)) return fail(c, "sysram.dat unreadable. Nothing changed.");
	if (rdn(FUN, FORG, len) != len) return fail(c, "funcset.dat unreadable. Nothing changed.");
	for (i = REC_REG; i < REC_NAME + NLEN; i++)
		if (FORG[i] != rec[i]) return fail(c, "funcset.dat layout not as expected. Nothing changed.");
	if (reg_flag(FORG) > 1 || !name_ok(FORG + REC_NAME)) return fail(c, "funcset.dat layout not as expected. Nothing changed.");
	if (!backup(BAK, ORG, OS_SYSRAM_LEN) || !backup(FBAK, FORG, len)) return fail(c, "Backup to card failed. Nothing changed.");
	puts_(c, "Backups: \\\\crd0\\SYSRAM.BAK, FUNCSET.BAK", 0x07e0); nl(c);

	/* (2) the OS must be in a state where it would save settings itself */
	if (!os_save_ready(f)) return fail(c, "OS says settings can't be saved now. Nothing changed.");

	/* (3) + (4) */
	show(c, "New name:       ", name, 1);
	if (!put_name(c, f, name, 1, CHK)) return 0;
	nl(c); puts_(c, "Saved the way the settings menu does.", 0x07e0); nl(c);
	puts_(c, "Should survive a battery swap.", 0x07e0); nl(c);
	return 1;
}
int entry(u32 *a, u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a, u32 d)
{
	cur cc; (void)a; (void)d;
	fill(0, 0, 528, 320, 0); cc.x = cc.y = 0;
	puts_(&cc, "NAMESET v5 - set owner name (no keyboard)", 0xffe0); nl(&cc); nl(&cc);
	run(&cc); nl(&cc);
	puts_(&cc, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0); wait_key(60);
	return -2;
}
