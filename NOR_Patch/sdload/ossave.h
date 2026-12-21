/* Save the owner name through the OS's own routines, the same way the 設定 menu does.
 *
 * TWO stores hold the name (measured on CY104):
 *  - \\drv0\data\funcset.dat, 0xBC bytes, loaded at boot into RAM 0x8C0F8F2C..0x8C0F8FE7. The owner name is at
 *    +0x4C (0x8C0F8F78, 26 bytes) and the 4-digit password at +0x67 (0x8C0F8F93). THIS is what the menu and the
 *    See You screen show, and what a cold boot reloads the name from. The menu's 登録/変更 handler (0x802C0D58)
 *    copies the new name in and saves with 0x802C52AA(path, 0x8C0F8F2C, 0xBC, 1): journaled open (mode 4, or
 *    delete + create 0x104), write, close.
 *  - the live settings block ("SYSRAM", below), which also carries a name copy at 0x8C000024.
 * v3 only saved SYSRAM, so the name still reverted after a battery swap. v4 saves funcset.dat too.
 *
 * Live settings ("SYSRAM") are the 2 KB at 0x8C000000. The OS keeps them in battery-backed RAM and saves them to
 * \\drv0\sys_bak\sysram.dat with its file-service call #19 (B image 0x8003d1a4: journaled open 0x44, write 2048
 * bytes, close; the journaled close also syncs the drive). On a cold boot (batteries out) the OS rolls back any
 * unfinished journal entries, then reloads 0x8C000000 from sysram.dat. A plain create/write from homebrew is not
 * synced, so it can still be sitting in RAM caches when the batteries come out, and it is lost.
 *
 * The OS reaches call #19 through the thunk at 0x80350e68 (jumps via *(0xfd800334) with r0=0x13), and only saves
 * when the 0xfd800344 service #13 (thunk 0x80350ea4) returns non-zero. Both thunks are checked byte-for-byte
 * first, so on any other firmware the tool refuses instead of jumping somewhere random.
 * Addresses measured on the XD-A4800 (CY104, OS 01.01). */
#define OS_SYSRAM      ((volatile unsigned char *)0x8C000000)
#define OS_SYSRAM_LEN  0x800
#define OS_SAVE_THUNK  0x80350e68u
#define OS_READY_THUNK 0x80350ea4u

static int thunk_ok(unsigned int a, unsigned short idx, unsigned int disp)
{
	const volatile unsigned short *w = (const volatile unsigned short *)a;
	const volatile unsigned int *p = (const volatile unsigned int *)(a + 8);
	return w[0] == 0xd101 && w[1] == 0x6112 && w[2] == 0x412b && w[3] == (unsigned short)(0xe000 | idx) && *p == disp;
}
/* 1 if this is the firmware the addresses were measured on */
static int os_save_known(void) { return thunk_ok(OS_SAVE_THUNK, 0x13, 0xfd800334u) && thunk_ok(OS_READY_THUNK, 0x0d, 0xfd800344u); }
/* the OS's own "OK to write settings now" check (same test it makes before saving) */
static int os_save_ready(void) { return ((int (*)(void))OS_READY_THUNK)() != 0; }
/* save 0x8C000000..+0x800 to sysram.dat the OS way. 0 = saved; -5 storage not ready; -6 storage locked
 * (e.g. USB link active); -0x17 \\drv0 not mounted; other negatives = file error. */
static int os_save_sysram(void) { return ((int (*)(volatile void *, int, int))OS_SAVE_THUNK)(OS_SYSRAM, OS_SYSRAM_LEN, 0); }
/* funcset.dat (owner name + password record) */
#define OS_FUNCSET      ((volatile unsigned char *)0x8C0F8F2C)
#define OS_FUNCSET_LEN  0xBC
#define OS_FUNCSET_SAVE 0x802c52aau
#define OS_FUNCSET_PATH 0x8035fe81u   /* the OS's own "\\drv0\data\funcset.dat" string */
static int funcset_known(void)
{
	static const unsigned short code[] = { 0x2fd6, 0x2fe6, 0x4f22, 0x7ff4, 0x2778, 0x1f62 };
	const char *want = "\\\\drv0\\data\\funcset.dat";
	const volatile unsigned short *w = (const volatile unsigned short *)OS_FUNCSET_SAVE;
	const volatile char *p = (const volatile char *)OS_FUNCSET_PATH;
	int i;
	for (i = 0; i < 6; i++) if (w[i] != code[i]) return 0;
	for (i = 0; want[i]; i++) if (p[i] != want[i]) return 0;
	return p[i] == 0;
}
/* save 0x8C0F8F2C..+0xBC to funcset.dat exactly as the menu does. 0 = saved, negative = file error */
static int os_save_funcset(void)
{
	return ((int (*)(const volatile char *, volatile void *, int, int))OS_FUNCSET_SAVE)
		((const volatile char *)OS_FUNCSET_PATH, OS_FUNCSET, OS_FUNCSET_LEN, 1);
}
static const char *os_save_err(int rc)
{
	switch (rc) { case -5: return "storage not ready"; case -6: return "storage locked (USB?)";
	case -0x17: return "drv0 not mounted"; default: return "file error"; }
}
