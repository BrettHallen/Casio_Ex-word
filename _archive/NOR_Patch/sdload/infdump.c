/*
 * INFDUMP: SDBOOT program (XD-A4800). Read-only on internal storage.
 * Copies the settings/ownership files in the root of \\drv0 (user.inf, admini.inf, authinfo.inf, ...) and
 * \\drv0\sys_bak into \\crd0\INFDUMP.BIN (same LBL4 container as MAPPER4; split with labels_split.py),
 * to find where the owner name is stored.
 * Record = "LBL4" + path[60] (NUL padded) + u32 BE file size + u32 BE bytes stored + data, padded to 4.
 * Each file is capped at 48 KB. Ends with a record whose path is "END".
 */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
int sys_findfirst(const char *, int *, char *, u32 *); int sys_findnext(int, char *, u32 *); int sys_findclose(int);

#define BUF     ((unsigned char *)0x74005000)   /* 8 KB copy buffer (image must stay below this) */
#define BUFSZ   0x2000
#define CAP     (48 * 1024)


static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static char *scpy(char *d, const char *s) { while ((*d = *s++)) d++; return d; }
static void be32(unsigned char *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

#define DATA __attribute__((section(".data")))
static int ofd DATA = -1, nfiles DATA = 0, nfail DATA = 0;
static u32 total DATA = 0;
static cur *C DATA = 0;

static void status(const char *s, u16 col) { if (C->y > 24) { fill(0, 24, 528, 296, 0); C->y = 2; } puts_(C, s, col); nl(C); }

static void record(const char *path, u32 size, u32 stored)
{
	unsigned char h[72]; int i, n = slen(path);
	for (i = 0; i < 72; i++) h[i] = 0;
	h[0] = 'L'; h[1] = 'B'; h[2] = 'L'; h[3] = '4';
	for (i = 0; i < n && i < 59; i++) h[4 + i] = path[i];
	be32(h + 64, size); be32(h + 68, stored);
	sys_write(ofd, h, 72); total += 72;
}

/* copy one file into LABELS.BIN; returns 1 if it opened */
static int copyfile(const char *path)
{
	int fd, sz, left, got, pad;
	fd = sys_open(path, 1);
	if (fd < 0) return 0;
	sz = sys_get_filesize(fd);
	if (sz < 0) sz = 0;
	left = sz > CAP ? CAP : sz;
	record(path, (u32)sz, (u32)left);
	while (left > 0) {
		got = sys_read(fd, BUF, left > BUFSZ ? BUFSZ : left);
		if (got <= 0) break;
		sys_write(ofd, BUF, got); total += got; left -= got;
	}
	while (left > 0) { int k = left > BUFSZ ? BUFSZ : left, i; for (i = 0; i < k; i++) BUF[i] = 0; sys_write(ofd, BUF, k); left -= k; total += k; nfail++; }
	pad = (4 - ((u32)(sz > CAP ? CAP : sz) & 3)) & 3;   /* stored count + zero fill always = header count */
	if (pad) { BUF[0] = BUF[1] = BUF[2] = 0; sys_write(ofd, BUF, pad); total += pad; }
	sys_close(fd);
	nfiles++;
	return 1;
}

static void copydir(const char *dir)
{
	char pat[96], name[96], path[160]; u32 attr; int h = -1, n = 0;
	scpy(scpy(pat, dir), "\\*.*");
	if (sys_findfirst(pat, &h, name, &attr) != 0) return;
	do {
		if (!(attr & 0x10) && name[0] != '.') { scpy(scpy(scpy(path, dir), "\\"), name); copyfile(path); }
		n++;
	} while (n < 300 && sys_findnext(h, name, &attr) == 0);
	sys_findclose(h);
}

int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	const char *outp = "\\\\crd0\\INFDUMP.BIN";
	cur cc; int r;
	(void)os_arg; (void)dispatcher;
	C = &cc;
	fill(0, 0, 528, 320, 0); cc.x = cc.y = 0;
	puts_(&cc, "INFDUMP - writing \\\\crd0\\INFDUMP.BIN", 0xffe0); nl(&cc); nl(&cc);
	sys_delete(outp);
	r = sys_create(outp, 1);
	ofd = sys_open(outp, 2);
	if (ofd < 0) { puts_(&cc, "Can't create INFDUMP.BIN: create ", 0xf800); hex(&cc, (u32)r); puts_(&cc, " open ", 0xf800); hex(&cc, (u32)ofd); nl(&cc); goto done; }
	status("\\\\drv0", 0x07ff);
	copydir("\\\\drv0");
	status("\\\\drv0\\sys_bak", 0x07ff);
	copydir("\\\\drv0\\sys_bak");
	record("END", 0, 0);
	sys_close(ofd);
	nl(&cc); puts_(&cc, "Done. files ", 0x07e0); hex(&cc, (u32)nfiles); puts_(&cc, " bytes ", 0x07e0); hex(&cc, total); nl(&cc);
done:
	puts_(&cc, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0);
	wait_key(60);
	return -2;
}
