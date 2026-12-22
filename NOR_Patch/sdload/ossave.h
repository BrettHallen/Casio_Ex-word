/* Find and save the owner name through the OS's own routines, the same way the 設定 menu does.
 *
 * TWO stores hold the name (traced on CY104 and CY468; same layout, different addresses):
 *  - \\drv0\data\funcset.dat, the owner record, loaded at boot into RAM. THIS is what the menu shows and what a
 *    cold boot reloads the name from:
 *      +0x44 title (0 none, 1 Mr., 2 Ms.)     +0x48 "name registered" flag (1 = yes; else the name isn't shown)
 *      +0x4C name, 26 bytes space-padded, NUL +0x67 4-digit password, NUL (4 spaces = none)
 *    The menu's 登録/変更 handler fills it in, sets the flag, and saves with save(path, rec, len, 1): journaled open
 *    (mode 4, or delete + create 0x104), write, close.
 *  - the live settings block ("SYSRAM"), 2 KB of battery-backed RAM at 0x8C000000, which carries a copy of the name
 *    at +0x24 (NUL at +0x3E; first byte 0 = no name) for the See You screen. The OS saves it to
 *    \\drv0\sys_bak\sysram.dat with file-service call #19 (journaled open 0x44, write 2048 bytes, close + sync),
 *    reached through a thunk that jumps via *(0xfd800334) with r0=0x13. It only does so when the 0xfd800344 service
 *    #13 (second thunk) returns non-zero.
 * A plain create/write from homebrew isn't synced and is lost when the batteries come out, hence the OS calls.
 *
 * os_fw_find() checks the thunks, the save routine, the path string, and the menu code's own constants (record,
 * path, save routine, length) before anything is used. On any other firmware the tools refuse. */
#define OS_SYSRAM     ((volatile unsigned char *)0x8C000000)
#define OS_SYSRAM_LEN 0x800
#define SYS_NAME 0x24
#define SYS_TITLE 0x3F
#define REC_REG  0x48
#define REC_NAME 0x4C
#define REC_MAX  0xE0
#define NLEN     26

typedef struct {
	const char *name;
	unsigned int rec, len;     /* owner record in RAM, and its size = size of funcset.dat */
	unsigned int save, path;   /* record save routine, the OS's "\\drv0\data\funcset.dat" string */
	unsigned int pool;         /* menu delete-name handler's constants: rec, path, save */
	unsigned int lenins;       /* its "mov #len,r6" instruction */
	unsigned int sthunk, rthunk; /* sysram save thunk, "OK to save" thunk */
} osfw;
static const osfw os_fw[] = {
	{ "XD-A4800 (CY104)", 0x8C0F8F2C, 0xBC, 0x802C52AA, 0x8035FE81, 0x802C0FA0, 0x802C0E18, 0x80350E68, 0x80350EA4 },
	{ "XD-N4800 (CY468)", 0x8C1535F4, 0xE0, 0x802F3226, 0x8038D665, 0x802F053C, 0x802F0332, 0x8037A504, 0x8037A534 },
};
#define OS_REC(f) ((volatile unsigned char *)(f)->rec)

static int thunk_ok(unsigned int a, unsigned short idx, unsigned int disp)
{
	const volatile unsigned short *w = (const volatile unsigned short *)a;
	const volatile unsigned int *p = (const volatile unsigned int *)(a + 8);
	return w[0] == 0xd101 && w[1] == 0x6112 && w[2] == 0x412b && w[3] == (unsigned short)(0xe000 | idx) && *p == disp;
}
static int fw_ok(const osfw *f)
{
	static const unsigned short code[] = { 0x2fd6, 0x2fe6, 0x4f22, 0x7ff4, 0x2778, 0x1f62 };
	const char *want = "\\\\drv0\\data\\funcset.dat";
	const volatile unsigned int *k = (const volatile unsigned int *)f->pool;
	const volatile unsigned short *w = (const volatile unsigned short *)f->save;
	const volatile char *p = (const volatile char *)f->path;
	int i;
	if (k[0] != f->rec || k[1] != f->path || k[2] != f->save) return 0;
	if (*(const volatile unsigned short *)f->lenins != (0xe600 | f->len)) return 0;
	if (!thunk_ok(f->sthunk, 0x13, 0xfd800334u) || !thunk_ok(f->rthunk, 0x0d, 0xfd800344u)) return 0;
	for (i = 0; i < 6; i++) if (w[i] != code[i]) return 0;
	for (i = 0; want[i]; i++) if (p[i] != want[i]) return 0;
	return p[i] == 0;
}
/* the firmware we're running on, or 0 if it isn't one the addresses were traced on */
static const osfw *os_fw_find(void)
{
	unsigned int i;
	for (i = 0; i < sizeof os_fw / sizeof os_fw[0]; i++) if (fw_ok(&os_fw[i])) return &os_fw[i];
	return 0;
}
/* the OS's own "OK to write settings now" check (same test it makes before saving) */
static int os_save_ready(const osfw *f) { return ((int (*)(void))f->rthunk)() != 0; }
/* save 0x8C000000..+0x800 to sysram.dat the OS way. 0 = saved; -5 storage not ready; -6 storage locked
 * (e.g. USB link active); -0x17 \\drv0 not mounted; other negatives = file error. */
static int os_save_sysram(const osfw *f) { return ((int (*)(volatile void *, int, int))f->sthunk)(OS_SYSRAM, OS_SYSRAM_LEN, 0); }
/* save the owner record to funcset.dat exactly as the menu does. 0 = saved, negative = file error */
static int os_save_funcset(const osfw *f)
{
	return ((int (*)(const volatile char *, volatile void *, int, int))f->save)
		((const volatile char *)f->path, OS_REC(f), (int)f->len, 1);
}
static const char *os_save_err(int rc)
{
	switch (rc) { case -5: return "storage not ready"; case -6: return "storage locked (USB?)";
	case -0x17: return "drv0 not mounted"; default: return "file error"; }
}

/* --- shared by NAMESET and RSTNAME --- */
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
static const char *SYS = "\\\\drv0\\sys_bak\\sysram.dat", *BAK = "\\\\crd0\\SYSRAM.BAK";
static const char *FUN = "\\\\drv0\\data\\funcset.dat", *FBAK = "\\\\crd0\\FUNCSET.BAK";

/* read a file that must be exactly sz bytes: sz on success, -1 can't open, -2 wrong size, -3 read error */
static int rdn(const char *p, unsigned char *b, int sz)
{
	int fd = sys_open(p, 1), n;
	if (fd < 0) return -1;
	if (sys_get_filesize(fd) != sz) n = -2;
	else if (sys_read(fd, b, sz) != sz) n = -3;
	else n = sz;
	sys_close(fd);
	return n;
}
/* name field: printable ASCII padded with spaces, or NULs where no name is set */
static int name_ok(const unsigned char *b)
{
	int i;
	for (i = 0; i < NLEN; i++) if (b[i] && (b[i] < 0x20 || b[i] > 0x7e)) return 0;
	return 1;
}
static int sysram_ok(const unsigned char *b)
{
	const char *m = "_FLASH_IS_ALIVE_"; int i;
	for (i = 0; m[i]; i++) if (b[0x0a + i] != (unsigned char)m[i]) return 0;
	return name_ok(b + SYS_NAME);
}
static unsigned int reg_flag(const volatile unsigned char *rec)
{
	rec += REC_REG;
	return (unsigned int)rec[0] << 24 | (unsigned int)rec[1] << 16 | (unsigned int)rec[2] << 8 | rec[3];
}
static void show(cur *c, const char *t, const volatile unsigned char *b, int set)
{
	int i;
	puts_(c, t, 0xffff);
	if (!set) { puts_(c, "(none set)", 0x07ff); nl(c); return; }
	putc_(c, '"', 0x07ff);
	for (i = 0; i < NLEN && b[i]; i++) putc_(c, (char)b[i], 0x07ff);
	putc_(c, '"', 0x07ff); nl(c);
}
static int fail(cur *c, const char *m) { nl(c); puts_(c, m, 0xf800); nl(c); return 0; }

/* Put a name (or no name, set = 0) into both RAM copies the way the OS does, save both files with the OS's
 * routines, and re-read them. chk = 2 KB scratch. Title and password are left alone. */
static int put_name(cur *c, const osfw *f, const unsigned char *name, int set, unsigned char *chk)
{
	volatile unsigned char *r = OS_REC(f), *s = OS_SYSRAM;
	int i, rc;
	for (i = 0; i < NLEN; i++) r[REC_NAME + i] = name[i];
	r[REC_NAME + NLEN] = 0;
	r[REC_REG] = r[REC_REG + 1] = r[REC_REG + 2] = 0; r[REC_REG + 3] = (unsigned char)set;
	if (set) { for (i = 0; i < NLEN; i++) s[SYS_NAME + i] = name[i]; s[SYS_NAME + NLEN] = 0; }
	else { s[SYS_NAME] = 0; s[SYS_TITLE] = 0; }

	/* owner record -> funcset.dat: this is what a cold boot reloads */
	rc = os_save_funcset(f);
	if (rc != 0) {
		nl(c); puts_(c, "funcset.dat save failed ", 0xf800); hex(c, (u32)rc); nl(c);
		puts_(c, "Change only lasts until the batteries come out.", 0xffe0); nl(c); return 0;
	}
	if (rdn(FUN, chk, (int)f->len) != (int)f->len) return fail(c, "Saved, but funcset.dat re-read failed.");
	show(c, "funcset.dat:    ", chk + REC_NAME, reg_flag(chk) == 1);
	for (i = 0; i < NLEN; i++) if (chk[REC_NAME + i] != name[i]) return fail(c, "funcset.dat doesn't match.");
	if (reg_flag(chk) != (unsigned int)set) return fail(c, "funcset.dat doesn't match.");

	/* settings block -> sysram.dat */
	rc = os_save_sysram(f);
	if (rc != 0) {
		nl(c); puts_(c, "sysram.dat save failed: ", 0xf800); puts_(c, os_save_err(rc), 0xf800); putc_(c, ' ', 0); hex(c, (u32)rc); nl(c);
		return 0;
	}
	if (rdn(SYS, chk, OS_SYSRAM_LEN) != OS_SYSRAM_LEN) return fail(c, "Saved, but sysram.dat re-read failed.");
	show(c, "sysram.dat:     ", chk + SYS_NAME, chk[SYS_NAME] != 0);
	for (i = 0; i < (set ? NLEN : 1); i++)
		if (chk[SYS_NAME + i] != (set ? name[i] : 0)) return fail(c, "sysram.dat doesn't match.");
	return 1;
}
