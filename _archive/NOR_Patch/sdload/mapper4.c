/*
 * MAPPER4: SDBOOT program (XD-A4800). Read-only on internal storage.
 * MAPPER3 showed most built-in dictionaries keep their name only as a picture (labeldic.cji, label.gra,
 * title.gra in \\data0\cjNNN). MAPPER4 copies those files, plus every file in \\data0\menu_jp, into one
 * container file \\crd0\LABELS.BIN so the pictures can be decoded on a PC (tools: labels_split.py).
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

static const char *const ids[] = { "cj010", "cj323", "cj131", "cj109", "cj179", "cj136", "cj013", "cj019", "cj167", "cj166", "cj081", "cj353", "cj478", "cj350", "cj448", "cj115", "cj321", "cj005", "cj359", "cj137", "cj146", "cj161", "cj147", "cj158", "cj042", "cj477", "cj439", "cj468", "cj465", "cj459", "cj466", "cj460", "cj461", "cj462", "cj464", "cj463", "cj177", "cj178", "cj100", "cj128", "cj479", "cj481", "cj324", "cj327", "cj192", "cj194", "cj193", "cj331", "cj315", "cj454", "cj371", "cj173", "cj175", "cj174", "cj304", "cj370", "cj163", "cj164", "cj187", "cj148", "cj381", "cj138", "cj030", "cj032", "cj033", "cj034", "cj031", "cj045", "cj046", "cj452", "cj106", "cj107", "cj108", "cj182", "cj486", "cj022", "cj317", "cj185", "cj018", "cj135", "cj332", "cj112", "cj361", "cj111", "cj113", "cj051", "cj160", "cj351", "cj423", "cj328", "cj395", "cj165", "cj049", "cj329", "cj176", "cj197", "cj198" };
#define NIDS ((int)(sizeof(ids) / sizeof(ids[0])))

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
	static const char *const files[] = { "labeldic.cji", "label.gra", "title.gra", "icon24.gra" };
	const char *outp = "\\\\crd0\\LABELS.BIN";
	cur cc; char path[128], *p; int i, j, r;
	(void)os_arg; (void)dispatcher;
	C = &cc;
	fill(0, 0, 528, 320, 0); cc.x = cc.y = 0;
	puts_(&cc, "MAPPER4 - writing \\\\crd0\\LABELS.BIN", 0xffe0); nl(&cc); nl(&cc);
	sys_delete(outp);
	r = sys_create(outp, 1);
	ofd = sys_open(outp, 2);
	if (ofd < 0) { puts_(&cc, "Can't create LABELS.BIN: create ", 0xf800); hex(&cc, (u32)r); puts_(&cc, " open ", 0xf800); hex(&cc, (u32)ofd); nl(&cc); goto done; }
	status("\\\\data0\\menu_jp", 0x07ff);
	copydir("\\\\data0\\menu_jp");
	for (i = 0; i < NIDS; i++) {
		p = scpy(scpy(scpy(path, "\\\\data0\\"), ids[i]), "\\");
		if ((i & 7) == 0) status(ids[i], 0x07ff);
		for (j = 0; j < 4; j++) { scpy(p, files[j]); copyfile(path); }
	}
	record("END", 0, 0);
	sys_close(ofd);
	nl(&cc); puts_(&cc, "Done. files ", 0x07e0); hex(&cc, (u32)nfiles); puts_(&cc, " bytes ", 0x07e0); hex(&cc, total);
	puts_(&cc, " short ", 0x07e0); hex(&cc, (u32)nfail); nl(&cc);
done:
	puts_(&cc, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0);
	wait_key(60);
	return -2;
}
