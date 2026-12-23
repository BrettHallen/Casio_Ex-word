/* PC shim for exzim.c: fake LCD, scripted keyboard, OS file calls mapped onto $ZROOT/crd0. Same memory size as the unit. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <dirent.h>
#include "../font8x12.h"
#include "../colors.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#ifndef HEAPSZ
#define HEAPSZ (0x7800 - 11932)
#endif
static u8 heapbuf[HEAPSZ + 64] __attribute__((aligned(16)));   /* +64: 64-bit pointers and test counters */
#define heap heapbuf
#define HEAP_END ((char *)heapbuf + sizeof heapbuf)
#define POLL_DELAY(n) ((void)0)
#define memcpy z_memcpy
#define memset z_memset
void *memcpy(void *, const void *, __SIZE_TYPE__);
void *memset(void *, int, __SIZE_TYPE__);
static int host_quiet;
static u16 fb[320][528]; static int wx0, wy0, wx1, wy1, px_, py_;
static void win(u16 x, u16 y, u16 w, u16 h)
{ if (x + w > 528 || y + h > 320 || !w || !h) { fprintf(stderr, "bad window\n"); exit(1); } wx0 = px_ = x; wy0 = py_ = y; wx1 = x + w; wy1 = y + h; }
static void lw(u16 v) { if (py_ >= wy1) { fprintf(stderr, "write past window\n"); exit(1); } fb[py_][px_] = v; if (++px_ >= wx1) { px_ = wx0; py_++; } }
static void fill(u16 x, u16 y, u16 w, u16 h, u16 c) { u32 n = (u32)w * h; win(x, y, w, h); while (n--) lw(c); }
static u16 sfb[96][240];        /* the small panel, only there if PANEL is set */
static void dump(int n)
{
	char s[64]; FILE *f; int x, y; sprintf(s, "frames/f%03d.ppm", n); f = fopen(s, "wb"); fprintf(f, "P6 528 320 255\n");
	for (y = 0; y < 320; y++) for (x = 0; x < 528; x++) { u16 c = fb[y][x]; fputc((c >> 11) << 3, f); fputc(((c >> 5) & 63) << 2, f); fputc((c & 31) << 3, f); }
	fclose(f);
	if (!getenv("PANEL")) return;
	sprintf(s, "frames/p%03d.ppm", n); f = fopen(s, "wb"); fprintf(f, "P6 240 96 255\n");
	for (y = 0; y < 96; y++) for (x = 0; x < 240; x++) { u16 c = sfb[y][x]; fputc((c >> 11) << 3, f); fputc(((c >> 5) & 63) << 2, f); fputc((c & 31) << 3, f); }
	fclose(f);
}
/* Keyboard script on stdin. Key i of ../../keymap/keymap.h (its K_ code) sits at scan code i * 2.
 * ~X = that key without typing: ~D delete, ~S shift, ~U up, ~N down, ~L left, ~R right, ~P page up, ~Q page down, ~B back,
 * ~A speaker, ~u ~n ~l ~r left cursor keys, ~O a tap on the touch pad, ~Z a key that isn't in the map, ~F save a frame, ~T let 200 seconds pass. */
static u16 kbd[6]; static int phase, idle, frame_no, touch;
static u16 *host_kbd(void);
static int os_touch(void) { host_kbd(); return touch; }     /* a pad read moves the script on, like a key read */
static int os_has_touch(void) { return 1; }
static void on_idle(void);
static int next_key(void)
{
	static const char sh[] = ".;/$3%&,8\"?'):9014(57+2*6!"; static int pend = -1; int c; const char *p;
	if (pend >= 0) { c = pend; pend = -1; return c; }
	c = getchar();
	if (c == EOF) { on_idle(); exit(0); }
	if (c == '~') { c = getchar(); if (c == 'F') { dump(frame_no++); return next_key(); } if (c == 'T') { idle = 200 * 18; return -1; }
		if (!(p = strchr("D.SUN.LRPQBAunlrZ    O", c))) exit(1); return 27 + (int)(p - "D.SUN.LRPQBAunlrZ    O"); }
	if (c == '\n') { on_idle(); return 28; }
	if (c == ' ') return 26;
	if (c == '-') { pend = 26; return 29; }
	if (c >= 'a' && c <= 'z') return c - 'a';
	if ((p = strchr(sh, c))) { pend = (int)(p - sh); return 29; }
	fprintf(stderr, "no key for %c\n", c); exit(1);
}
static u8 rsec_v;
static int tapping;                /* a tap: 30 reads up (EXZIM wants to see the pen up first), 30 down, 30 up */
static u16 *host_kbd(void)
{
	if (tapping) { tapping--; touch = tapping >= 30 && tapping < 60; return kbd; }
	if (idle) { if (!(--idle % 18)) rsec_v++; return kbd; }
	if (++phase >= 18) { int k = next_key() * 2; phase = 0; memset(kbd, 0, sizeof kbd); if (k == 96) { tapping = 90; return kbd; } if (k >= 0) kbd[k >> 4] = (u16)(1 << (k & 15)); }
	else if (phase == 9) { int i; for (i = 0; i < 6; i++) kbd[i] = 0; }
	return kbd;
}
#define KEYSC host_kbd()
#define RSEC (&rsec_v)
/* what ../../sdload/subscr.h leaves to PC builds */
#define ss_open(s) (getenv("PANEL") != 0)
#define ss_close(s) ((void)0)
static void ss_line(int x, int y, int w, const u16 *p) { if (x < 0 || y < 0 || w < 1 || x + w > 240 || y > 95) { fprintf(stderr, "outside the panel\n"); exit(1); } while (w--) sfb[y][x++] = *p++; }
/* files */
static FILE *fds[16]; static int nreads; static long nbytes;
static void map(const char *p, char *o) { sprintf(o, "%s/", getenv("ZROOT") ? getenv("ZROOT") : "card"); o += strlen(o); while (*p == '\\') p++; for (; *p; p++) *o++ = *p == '\\' ? '/' : *p; *o = 0; }
static int sys_open(const char *p, int m) { char s[512]; int i; map(p, s); for (i = 3; fds[i]; i++) ; fds[i] = fopen(s, m == 2 ? "r+b" : "rb"); return fds[i] ? i : -14; }
static int sys_close(int f) { if (!fds[f]) { fprintf(stderr, "bad close\n"); exit(1); } fclose(fds[f]); fds[f] = 0; return 0; }
static int sys_read(int f, void *b, int n) { nreads++; nbytes += n; return (int)fread(b, 1, (size_t)n, fds[f]); }
static int sys_get_filesize(int f) { long c = ftell(fds[f]), s; fseek(fds[f], 0, SEEK_END); s = ftell(fds[f]); fseek(fds[f], c, SEEK_SET); return (int)s; }
static int sys_seek(int f, int o, int w) { return fseek(fds[f], o, w) ? -1 : o; }
static int sys_create(const char *p, int a) { char s[512]; FILE *f; (void)a; map(p, s); f = fopen(s, "wb"); if (!f) return -11; fclose(f); return 0; }
static int sys_delete(const char *p) { char s[512]; map(p, s); return remove(s); }
static int sys_write(int f, const void *b, int n) { return (int)fwrite(b, 1, (size_t)n, fds[f]); }
static DIR *dh;
static int sys_findnext(int h, char *n, u32 *a) { struct dirent *d = readdir(dh); (void)h; if (!d) return -1; strcpy(n, d->d_name); *a = 1; return 0; }
static int sys_findfirst(const char *p, int *h, char *n, u32 *a) { char s[512]; map(p, s); *strrchr(s, '/') = 0; dh = opendir(s); if (!dh) return -33; *h = 1; return sys_findnext(1, n, a); }
static int sys_findclose(int h) { (void)h; closedir(dh); return 0; }
