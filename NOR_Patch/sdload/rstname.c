/* RSTNAME v5: undo NAMESET. Takes the old name (or "no name") from \\crd0\FUNCSET.BAK or, if that is missing,
 * \\crd0\SYSRAM.BAK, puts it back into both RAM copies, then saves funcset.dat and sysram.dat with the OS's own
 * routines, as the settings menu does (see ossave.h). Runs on the XD-A4800 (CY104) and XD-N4800 (CY468). The title
 * and password are left as they are. drv0 is never written directly. */
#include "lcd.h"
#include "ossave.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
#define BUF ((unsigned char *)0x74005000)
#define CHK ((unsigned char *)0x74006000)

static int run(cur *c)
{
	const osfw *f = os_fw_find();
	const volatile unsigned char *rec;
	unsigned char old[NLEN]; int i, n, set;

	if (!f) return fail(c, "Unknown firmware (not CY104 / CY468). Nothing changed.");
	rec = OS_REC(f);
	puts_(c, f->name, 0x8410); nl(c);

	n = rdn(FBAK, BUF, (int)f->len);
	if (n == (int)f->len) {
		if (reg_flag(BUF) > 1 || !name_ok(BUF + REC_NAME)) return fail(c, "FUNCSET.BAK isn't valid. Nothing changed.");
		set = (int)reg_flag(BUF);
		for (i = 0; i < NLEN; i++) old[i] = BUF[REC_NAME + i];
		puts_(c, "Using \\\\crd0\\FUNCSET.BAK", 0xffff); nl(c);
	} else if (n == -2) {
		return fail(c, "FUNCSET.BAK is from a different model. Nothing changed.");
	} else if (n == -1) {
		if (rdn(BAK, BUF, OS_SYSRAM_LEN) != OS_SYSRAM_LEN || !sysram_ok(BUF))
			return fail(c, "No valid FUNCSET.BAK or SYSRAM.BAK. Nothing changed.");
		set = BUF[SYS_NAME] != 0;
		for (i = 0; i < NLEN; i++) old[i] = set ? BUF[SYS_NAME + i] : ' ';
		puts_(c, "Using \\\\crd0\\SYSRAM.BAK", 0xffff); nl(c);
	} else return fail(c, "FUNCSET.BAK unreadable. Nothing changed.");

	show(c, "Current (menu): ", rec + REC_NAME, reg_flag(rec) == 1);
	show(c, "Restoring:      ", old, set);
	if (!os_save_ready(f)) return fail(c, "OS says settings can't be saved now. Nothing changed.");
	if (!put_name(c, f, old, set, CHK)) return 0;
	nl(c); puts_(c, "Restored and saved the way the settings menu does.", 0x07e0); nl(c);
	return 1;
}
int entry(u32 *a, u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a, u32 d)
{
	cur cc; (void)a; (void)d;
	fill(0, 0, 528, 320, 0); cc.x = cc.y = 0;
	puts_(&cc, "RSTNAME v5 - restore owner name from backup", 0xffe0); nl(&cc); nl(&cc);
	run(&cc); nl(&cc);
	puts_(&cc, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0); wait_key(60);
	return -2;
}
