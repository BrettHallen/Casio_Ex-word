/*
 * NDUMP with a progress display: add-in that copies the unit's NOR flash (the firmware) to a file.
 * Based on NOR Dumper v1.2 from github.com/dictscript/dictscript, which does the same with a blank screen. The file has the same
 * name, place and contents: <model>_NOR.BIN (e.g. C468_NOR.BIN), on the storage the add-in is installed on.
 * It only reads the flash. The one file it touches is the dump, replacing an earlier one.
 *
 * The original writes the whole flash with one call; this one writes it in STEP pieces and updates the screen in between.
 */
#include "lcd.h"
#include "oswake.h"

int sys_create(const char *path, int attr);
int sys_delete(const char *path);
int sys_open(const char *path, int mode);
int sys_close(int fd);
int sys_get_filesize(int fd);
int sys_write(int fd, const void *buf, int n);
void sys_dict_info(u32 *drv, char *id);

#define FLASH  0x80000000u
#define STEP   0x40000u            /* 256 KB: 128 updates for a 32 MB flash */
#define BAR_X  4
#define BAR_Y  116
#define BAR_W  512
#define BAR_H  20

struct r_hdr { char sig[12]; char model[4]; u32 magic; u32 nor_size; };

static int is_ram(u32 a) { return (a & 3) == 0 && a >= 0x8c000000 && a < 0x90000000; }

static const struct r_hdr *find_hdr(void)
{
	static const u32 at[2] = { 0x8000ff80, 0x8001ff80 };
	const char *want = "CASIODICS";
	int i, k;
	for (i = 0; i < 2; i++) {
		const struct r_hdr *h = (const struct r_hdr *)at[i];
		for (k = 0; k < 9 && h->sig[k] == want[k]; k++) ;
		if (k == 9) return h;
	}
	return 0;
}

static void at(cur *C, int x, int y) { C->x = x; C->y = y; }
static void line(int y, const char *s, u16 col) { cur c; at(&c, 0, y); puts_(&c, s, col); while (c.x < 64) putc_(&c, ' ', col); }
static void num(cur *C, u32 v, int width)       /* right-aligned */
{
	char b[11]; int n = 0;
	do b[n++] = (char)('0' + v % 10); while (v /= 10);
	while (width-- > n) putc_(C, ' ', C_FG);
	while (n) putc_(C, b[--n], C_FG);
}
static void mb(cur *C, u32 bytes, int width)    /* megabytes with two decimals */
{
	u32 f = (bytes & 0xfffff) * 100 >> 20;
	num(C, bytes >> 20, width); putc_(C, '.', C_FG); putc_(C, (char)('0' + f / 10), C_FG); putc_(C, (char)('0' + f % 10), C_FG);
}
static void mmss(cur *C, u32 s)
{
	num(C, s / 60, 2); putc_(C, ':', C_FG); putc_(C, (char)('0' + s % 60 / 10), C_FG); putc_(C, (char)('0' + s % 10), C_FG);
}
static u32 clock_s(void) { u8 v = *RSEC; return (u32)(v >> 4) * 10 + (v & 15); }

static void progress(u32 done, u32 total, u32 secs)
{
	cur c; u32 kb = done >> 10, tkb = total >> 10, w = (BAR_W - 4) * kb / tkb;
	if (w) fill(BAR_X + 2, BAR_Y + 2, (u16)w, BAR_H - 4, C_HI);
	at(&c, 0, 7); num(&c, 100 * kb / tkb, 3); puts_(&c, "%   ", C_FG);
	mb(&c, done, 2); puts_(&c, " of ", C_FG); mb(&c, total, 2); puts_(&c, " MB", C_FG);
	at(&c, 0, 12); puts_(&c, "Elapsed ", C_FG); mmss(&c, secs);
	puts_(&c, "    Left about ", C_FG);
	if (secs >= 3 && kb) mmss(&c, secs * ((tkb - kb) >> 8) / (kb >> 8)); else puts_(&c, "--:--", C_FG);
}

/* until any key changes, or 5 minutes: which key is which differs between models (same as BENCH) */
static void any_key(void)
{
	u16 idle[6]; int i, t = 0; u8 last; u32 n;
	for (n = 0; n < 0x100000; n++) (void)*RSEC;            /* let go of any key still held */
	for (i = 0; i < 6; i++) idle[i] = KEYSC[i];
	for (last = *RSEC; t < 300; ) {
		if (*RSEC != last) { last = *RSEC; if (++t == 50) os_wake(); }
		for (i = 0; i < 6; i++) if (KEYSC[i] != idle[i]) { os_wake(); return; }
	}
}

int ndump_main(u32 *r4)
{
	const struct r_hdr *h;
	char path[32], id[32]; const char *s, *err = 0; cur c;
	u32 drv = 0, size, done = 0, secs = 0, prev, now, woke = 0;
	int fd, n = 0, i, got = 0, made = 0;

	if (is_ram((u32)r4) && r4[0] == 1) return -1;          /* the OS's exit call, as in SDLOAD */
	os_wake();
	fill(0, 0, 528, 320, C_BG);
	line(0, "NDUMP - NOR flash dump", C_TITLE);

	h = find_hdr();
	if (!h) { err = "No CASIODICS header found: this model isn't supported."; goto out; }
	size = h->nor_size;
	if (size < 0x100000 || size > 0x4000000 || (size & (STEP - 1))) { err = "The flash size in the header makes no sense."; goto out; }

	sys_dict_info(&drv, id);
	for (s = drv ? "\\\\crd0\\" : "\\\\drv0\\"; *s; ) path[n++] = *s++;
	for (i = 0; i < 4; i++) path[n++] = h->model[i];
	for (s = "_NOR.BIN"; *s; ) path[n++] = *s++;
	path[n] = 0;
	at(&c, 0, 2); puts_(&c, "Model   ", C_FG); for (i = 0; i < 4; i++) putc_(&c, h->model[i], C_FG);
	at(&c, 0, 3); puts_(&c, "File    ", C_FG); puts_(&c, path, C_FG);
	at(&c, 0, 4); puts_(&c, "Saving to ", C_FG); puts_(&c, drv ? "the SD card" : "internal memory", C_FG);

	fill(BAR_X, BAR_Y, BAR_W, BAR_H, C_FG);
	fill(BAR_X + 2, BAR_Y + 2, BAR_W - 4, BAR_H - 4, C_BG);
	progress(0, size, 0);
	line(15, "Working. Please don't press any keys or remove the card.", C_FG);

	sys_delete(path);
	if (sys_create(path, 1) != 0) { err = "Can't create the file. Is the storage full?"; goto out; }
	made = 1;
	fd = sys_open(path, 3);
	if (fd <= 0) { err = "Can't open the file."; goto out; }
	prev = clock_s();
	while (done < size) {
		got = sys_write(fd, (const void *)(FLASH + done), (int)STEP);
		if (got != (int)STEP) { err = "Writing stopped early. Is the storage full?"; break; }
		done += STEP;
		now = clock_s(); secs += (now + 60 - prev) % 60; prev = now;
		if (secs - woke >= 20) { woke = secs; os_wake(); }  /* or the screen dims after a minute */
		progress(done, size, secs);
	}
	if (!err && sys_get_filesize(fd) != (int)size) err = "The finished file has the wrong size.";
	sys_close(fd);
out:
	os_wake();
	if (err) {
		line(15, "FAILED", C_ERR); line(16, err, C_ERR);
		if (made) { sys_delete(path); line(17, "The incomplete file was deleted.", C_FG); }
	} else {
		line(15, "Done. The whole flash was written.", C_OK);
		line(16, drv ? "Copy the file from the SD card." : "Fetch the file over USB with exword.", C_FG);
	}
	line(19, "Press any key to leave.", C_HI);
	any_key();
	return -2;
}
