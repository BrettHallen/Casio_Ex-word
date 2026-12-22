/* WHOAMI: read-only. Shows the current owner name and the 4-digit owner-name password together,
 * read straight from the live owner record in RAM. Writes nothing to the unit.
 * The record is the RAM copy of \\drv0\data\funcset.dat; its address differs per firmware, the layout doesn't:
 *   +0x4C name:     26 bytes, space-padded ASCII, NUL after
 *   +0x67 password: 4 ASCII digits, NUL after. The OS's own delete-name routine fills it with 4 spaces.
 * This is the reveal tool for a second-hand unit whose previous owner's password is unknown. */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");

#define NAME_OFS 0x4C
#define PW_OFS   0x67
#define NAME_LEN 26
#define ROM_HDR  0x8001FF80  /* "CASIODICS04R" + "Cnnn" */
#define PTR(a)   ((const volatile u8 *)(unsigned long)(a))

/* Known firmwares. `pool` is where the OS's delete-name routine keeps the record address, followed by the
 * address of the funcset.dat path string. Both must match before we trust `rec`. */
static const struct { const char *name; u32 pool, rec, path; } fw[] = {
	{ "XD-A4800 (CY104)", 0x802C0FA0, 0x8C0F8F2C, 0x8035FE81 },
	{ "XD-N4800 (CY468)", 0x802F053C, 0x8C1535F4, 0x8038D665 },
};
#define NFW ((int)(sizeof fw / sizeof fw[0]))

static u32 rd32(u32 a) { const volatile u8 *p = PTR(a); return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static void hex2(cur *c, u8 v) { putc_(c, "0123456789ABCDEF"[v >> 4], 0xffff); putc_(c, "0123456789ABCDEF"[v & 15], 0xffff); }
static int blank(const volatile u8 *p, int n) { while (n--) { u8 b = *p++; if (b != ' ' && b != 0) return 0; } return 1; }

int entry(u32 *a, u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a, u32 d)
{
	cur cc; const volatile u8 *nm, *pw; int i, end, m, alldigit;
	(void)a; (void)d;

	fill(0, 0, 528, 320, 0); cc.x = cc.y = 0;
	puts_(&cc, "WHOAMI - owner name & password", 0xffe0); nl(&cc);
	puts_(&cc, "(read only, from live RAM)", 0x8410); nl(&cc); nl(&cc);

	for (m = 0; m < NFW; m++)
		if (rd32(fw[m].pool) == fw[m].rec && rd32(fw[m].pool + 4) == fw[m].path) break;
	if (m == NFW) {
		puts_(&cc, "Unknown firmware: ", 0xf800);
		for (i = 0; i < 16; i++) putc_(&cc, (char)PTR(ROM_HDR)[i], 0xffff);
		nl(&cc); nl(&cc);
		puts_(&cc, "The owner record address isn't known for this model yet.", 0xffff); nl(&cc); nl(&cc);
		goto out;
	}
	nm = PTR(fw[m].rec + NAME_OFS); pw = PTR(fw[m].rec + PW_OFS);

	puts_(&cc, "Owner name: ", 0xffff);
	if (blank(nm, NAME_LEN)) puts_(&cc, "(none set)", 0x07ff);
	else {
		/* trim trailing padding */
		end = NAME_LEN; while (end > 0 && blank(nm + end - 1, 1)) end--;
		putc_(&cc, '"', 0x07ff);
		for (i = 0; i < end; i++) { u8 b = nm[i]; putc_(&cc, (b >= 0x20 && b <= 0x7e) ? (char)b : ' ', 0x07ff); }
		putc_(&cc, '"', 0x07ff);
	}
	nl(&cc); nl(&cc);

	alldigit = 1; for (i = 0; i < 4; i++) { if (pw[i] < '0' || pw[i] > '9') alldigit = 0; }
	puts_(&cc, "Password:   ", 0xffff);
	if (alldigit) {
		for (i = 0; i < 4; i++) putc_(&cc, (char)pw[i], 0x07e0);  /* green */
	} else if (blank(pw, 4)) {
		puts_(&cc, "(none set)", 0x07e0);
	} else {
		puts_(&cc, "(not 4 digits) ", 0xf800);
		for (i = 0; i < 4; i++) { hex2(&cc, pw[i]); putc_(&cc, ' ', 0xffff); }
	}
	nl(&cc); nl(&cc);
	puts_(&cc, fw[m].name, 0x8410); puts_(&cc, "  record @0x", 0x8410); hex(&cc, fw[m].rec); nl(&cc); nl(&cc);
out:
	puts_(&cc, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0);
	wait_key(60);
	return -2;
}
