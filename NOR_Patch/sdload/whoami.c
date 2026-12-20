/* WHOAMI: read-only. Shows the current owner name and the 4-digit owner-name password together,
 * read straight from the live settings copy in RAM. Writes nothing to the unit.
 *   name:     0x8C0F8F78  (space-padded ASCII, filled by the OS name copier at 0x802D4280)
 *   password: 0x8C0F8F93  (4 ASCII digits, offset 0x1B after the name, bounded by NUL)
 * This is the reveal tool for a second-hand unit whose previous owner's password is unknown. */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");

#define NAME_ADDR 0x8C0F8F78
#define PW_ADDR   0x8C0F8F93
#define NAME_LEN  26

int entry(u32 *a, u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a, u32 d)
{
	cur cc; const volatile u8 *nm = (const volatile u8 *)NAME_ADDR;
	const volatile u8 *pw = (const volatile u8 *)PW_ADDR;
	char s[NAME_LEN + 1]; int i, end, alldigit;
	(void)a; (void)d;

	fill(0, 0, 528, 320, 0); cc.x = cc.y = 0;
	puts_(&cc, "WHOAMI - owner name & password", 0xffe0); nl(&cc);
	puts_(&cc, "(read only, from live RAM)", 0x8410); nl(&cc); nl(&cc);

	/* owner name, trim trailing spaces */
	for (i = 0; i < NAME_LEN; i++) { u8 b = nm[i]; s[i] = (b >= 0x20 && b <= 0x7e) ? (char)b : ' '; }
	end = NAME_LEN; while (end > 0 && s[end - 1] == ' ') end--; s[end] = 0;
	puts_(&cc, "Owner name: ", 0xffff);
	puts_(&cc, "\"", 0x07ff); puts_(&cc, s, 0x07ff); puts_(&cc, "\"", 0x07ff); nl(&cc); nl(&cc);

	/* password: 4 bytes at PW_ADDR */
	alldigit = 1; for (i = 0; i < 4; i++) { if (pw[i] < '0' || pw[i] > '9') alldigit = 0; }
	puts_(&cc, "Password:   ", 0xffff);
	if (alldigit) {
		for (i = 0; i < 4; i++) putc_(&cc, (char)pw[i], 0x07e0);  /* green */
		nl(&cc);
	} else {
		puts_(&cc, "(not 4 digits) ", 0xf800);
		for (i = 0; i < 4; i++) { hex(&cc, pw[i]); putc_(&cc, ' ', 0xffff); }
		nl(&cc);
	}
	nl(&cc);
	puts_(&cc, "name @0x8C0F8F78  pw @0x8C0F8F93", 0x8410); nl(&cc); nl(&cc);

	puts_(&cc, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0);
	wait_key(60);
	return -2;
}
