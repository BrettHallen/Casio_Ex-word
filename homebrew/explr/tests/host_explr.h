/* PC shim for explr.c: fake LCD (dumps a PPM before every key wait), scripted keys, and the OS file syscalls
 * mapped onto a folder on the PC: \\vol\a\b -> $EXPLR_ROOT/vol/a/b. Build with tests/run.sh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "../font8x12.h"
#include "../colors.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;

static u16 fb[320][528];
static int wx0, wy0, wx1, wy1, px_, py_;
static void win(u16 x, u16 y, u16 w, u16 h)
{
	if (x + w > 528 || y + h > 320 || !w || !h) { fprintf(stderr, "bad window %d,%d %dx%d\n", x, y, w, h); exit(1); }
	wx0 = x; wy0 = y; wx1 = x + w; wy1 = y + h; px_ = x; py_ = y;
}
static void lw(u16 v)
{
	if (py_ >= wy1) { fprintf(stderr, "write past window\n"); exit(1); }
	fb[py_][px_] = v; if (++px_ >= wx1) { px_ = wx0; py_++; }
}
static void fill(u16 x, u16 y, u16 w, u16 h, u16 c) { u32 n = (u32)w * h; win(x, y, w, h); while (n--) lw(c); }

static int nframe;
static void dump(void)
{
	char n[64]; FILE *f; int x, y;
	sprintf(n, "frames/f%03d.ppm", nframe++);
	f = fopen(n, "wb"); fprintf(f, "P6 528 320 255\n");
	for (y = 0; y < 320; y++) for (x = 0; x < 528; x++) {
		u16 c = fb[y][x]; fputc((c >> 11) << 3, f); fputc(((c >> 5) & 63) << 2, f); fputc((c & 31) << 3, f);
	}
	fclose(f);
}

/* ---- scripted keys: EXPLR_KEYS="DDDO..." U D [ ] O L R (PgUp = '[', PgDn = ']') ---- */
static unsigned char sbuf[64000];   /* stands in for 0x74005000.. */
#define SCRATCH ((char *)sbuf)
#define BUF     (sbuf + 0x1a00)
/* fake NOR for \\sys0: tests/mockfs/nor.bin (made by mkmock.py), loaded on first use */
static unsigned char *host_nor_p;
static unsigned char *host_nor(void)
{
	if (!host_nor_p) {
		char m[512]; FILE *f; const char *r = getenv("EXPLR_ROOT"); if (!r) r = "mockfs";
		host_nor_p = calloc(1, 0x2000000);
		snprintf(m, sizeof m, "%s/nor.bin", r);
		if ((f = fopen(m, "rb"))) { if (fread(host_nor_p, 1, 0x2000000, f) == 0) { } fclose(f); }
	}
	return host_nor_p;
}
#define NOR_PTR(off) ((const volatile unsigned char *)(host_nor() + (off)))
typedef struct st_s st_s;
static const char *keys_left;
#define keys_start(s) do { (s)->rep = 0; keys_left = getenv("EXPLR_KEYS"); if (!keys_left) keys_left = ""; } while (0)
#define get_key(s, secs) host_get_key(&(s)->rep)
static int host_get_key(int *rep)
{
	char c; dump();
	*rep = 0;
	c = *keys_left ? *keys_left++ : 0;
	switch (c) {
	case 'U': return 1; case 'D': return 2; case '[': return 3; case ']': return 4;
	case 'O': return 5; case 'L': return 6; case 'R': return 7;
	default: return 0;
	}
}

/* ---- file syscalls ---- */
static void map(const char *p, char *o)
{
	const char *r = getenv("EXPLR_ROOT"); if (!r) r = "mockfs";
	while (*p == '\\') p++;
	strcpy(o, r); strcat(o, "/"); o += strlen(o);
	for (; *p; p++) *o++ = *p == '\\' ? '/' : *p;
	*o = 0;
}
static FILE *fds[16];
static int sys_open(const char *p, int mode)
{
	char m[512]; int i; struct stat st;
	map(p, m);
	if (stat(m, &st) || S_ISDIR(st.st_mode)) return -14;
	for (i = 3; i < 16 && fds[i]; i++) ;
	if (i == 16) return -20;
	fds[i] = fopen(m, mode == 2 ? "r+b" : "rb");
	return fds[i] ? i : -14;
}
static int sys_close(int fd) { if (fd < 3 || fd > 15 || !fds[fd]) { fprintf(stderr, "close bad fd %d\n", fd); exit(1); } fclose(fds[fd]); fds[fd] = 0; return 0; }
static int sys_read(int fd, void *b, int n) { return (int)fread(b, 1, (size_t)n, fds[fd]); }
static int sys_get_filesize(int fd) { long c = ftell(fds[fd]), s; fseek(fds[fd], 0, SEEK_END); s = ftell(fds[fd]); fseek(fds[fd], c, SEEK_SET); return (int)s; }
static int sys_seek(int fd, int off, int wh) { return fseek(fds[fd], off, wh) ? -1 : off; }
static int sys_create(const char *p, int a) { char m[512]; FILE *f; (void)a; map(p, m); f = fopen(m, "wb"); if (!f) return -11; fclose(f); return 0; }
static int sys_write(int fd, const void *b, int n) { return (int)fwrite(b, 1, (size_t)n, fds[fd]); }
static DIR *dh[8];
static int dh_card[8], dh_junk[8];
/* card listings as seen on HW (2026-12-21): same attrs as drv0 (folder 5, file 1); many folders have 8.3 aliases with
 * Shift-JIS bytes; plus a control-byte name, a deleted-looking name and a repeat, which EXPLR hides */
static int sys_findnext(int h, char *name, u32 *attr)
{
	static const char *jn[] = { "\x82\xa0" "ECHO~1", "\x83J\x83" "E~1", "A\x01h", "\xe5" "CHO~1", "ZEBRA", "ZEBRA" };
	static const u32 ja[] = { 5, 5, 5, 5, 5, 5 };
	struct dirent *d;
	if (dh_card[h] && dh_junk[h] < 6) { strcpy(name, jn[dh_junk[h]]); *attr = ja[dh_junk[h]]; dh_junk[h]++; return 0; }
	if (!(d = readdir(dh[h]))) return -1;
	strcpy(name, d->d_name);
	*attr = d->d_type == DT_DIR ? 5 : 1;
	return 0;
}
static int sys_findfirst(const char *pat, int *h, char *name, u32 *attr)
{
	char m[512], *star; int i;
	map(pat, m);
	star = strrchr(m, '/'); if (star) *star = 0;
	for (i = 0; i < 8 && dh[i]; i++) ;
	if (!(dh[i] = opendir(m))) return -0x21;
	*h = i; dh_card[i] = strstr(pat, "crd0") != 0 && getenv("EXPLR_JUNK") != 0; dh_junk[i] = 0;
	return sys_findnext(i, name, attr);
}
static int sys_findclose(int h) { closedir(dh[h]); dh[h] = 0; return 0; }
