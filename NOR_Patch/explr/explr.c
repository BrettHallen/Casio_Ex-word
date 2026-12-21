/*
 * EXPLR - file explorer for the Homebrew Launcher (XD-A4800, SDLOAD in the cj136m slot = 類語例解辞典).
 * An ordinary SDBOOT program: copy EXPLR.BIN into \HOMEBREW\ on the card and pick it in the launcher
 * (or copy it to the card root as SDBOOT.BIN to run it alone).
 *
 * Written from scratch for our SDBOOT ABI (code at 0x74000810, no .bss, OS file syscalls through the dispatcher
 * at [0x74000000]). It does the job EXWord Explorer's add-in (app id EXPLR, a gint program that can't load here)
 * would do: browse the unit's volumes and look inside files.
 *
 *   Volume list -> folders -> files. A file opens in a viewer:
 *     HEX   offset + 16 bytes per line
 *     TEXT  ASCII text, wrapped (Shift-JIS shows as '.')
 *     PIC   Casio .gra 1-bit picture (u16 BE width, u16 BE height, rows padded to bytes), e.g. title.gra
 *
 * Keys: Up/Down move, Page up/down jump (hold to speed up), 訳/決定 or Right = open, Left = back.
 *       In the viewer Right switches HEX / TEXT / PIC, Left or 訳/決定 closes the file.
 *       Exit with "[ Back to launcher ]" on the volume list (or 5 minutes idle).
 *
 * The default build (EXPLR.BIN) is READ-ONLY: it only uses open(read)/read/seek/size/close/findfirst/next/close.
 * Building with -DEXPLR_COPY (EXPLRCP.BIN) adds one write: in a folder list, Right on a file copies it to the card
 * root (\\crd0\NAME.EXT, 8.3 name, never overwrites an existing file) after a 訳/決定 confirm.
 * Nothing ever writes to internal memory or NOR.
 *
 * Findings this relies on (2026-12-20, XD-A4800 CY104): findfirst attr on \\drv0 is 5 for folders and 1 for files
 * (the card reports the same: folder = attr & 0x14 everywhere);
 * \\data0 is read-only through the OS;
 * \\data1 returns an error from findfirst on this unit (shown in the status line). \\sys0 is refused by the OS
 * (findfirst returns 0x1C), so EXPLR lists and reads it straight from the NOR directory table (see load_sys0).
 */
#ifdef HOST
#include "tests/host_explr.h"
#else
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
int sys_seek(int, int, int);
int sys_findfirst(const char *, int *, char *, u32 *); int sys_findnext(int, char *, u32 *); int sys_findclose(int);
#ifdef EXPLR_COPY
int sys_create(const char *, int); int sys_write(int, const void *, int);
#endif
#define SCRATCH ((char *)0x74005000)            /* MAXE x ESZ list entries (the image must stay below this) */
#define BUF     ((unsigned char *)0x74006a00)   /* BUFSZ read buffer, ends below 0x74008000 */
#endif

#define BUFSZ      0x1400
#define ESZ        41          /* entry: type byte + name (38 chars max) + NUL, attr byte at [ESZ-1] */
#define MAXE       160
#define COLS       65          /* 8 px glyphs from x=4 */
#define TITLE_ROW  0
#define LIST_TOP   2
#define LIST_ROWS  22
#define STATUS_ROW 24
#define HELP_ROW   25
#define PIC_Y      (4 + LIST_TOP * 12)
#define PIC_H      (LIST_ROWS * 12)
#define PIC_W      520
#define HEX_PAGE   (LIST_ROWS * 16)
#define IDLE_S     300

#define C_FG    0xffff
#define C_DIM   0x8410
#define C_TITLE 0x07ff
#define C_DIR   0xffe0
#define C_SEL   0x0010         /* selected row background */
#define C_ERR   0xf800
#define C_OK    0x07e0

enum { T_VOL = 'V', T_QUIT = 'Q', T_UP = 'U', T_DIR = 'D', T_FILE = 'F', T_LONG = 'L' };
enum { K_NONE, K_UP, K_DOWN, K_PGUP, K_PGDN, K_OK, K_LEFT, K_RIGHT };
enum { M_HEX, M_TEXT, M_PIC };

static const char *const vol_name[] = { "drv0", "data0", "data1", "sys0", "crd0" };
static const char *const vol_info[] = {
	"internal user memory (memos, settings, add-ins)",
	"built-in dictionaries (read-only)",
	"second data area (not on every unit)",
	"system area: plugins, fonts (read from NOR)",
	"SD card",
};
#define NVOL 5

typedef struct {
	char path[168];            /* "" = volume list, else "\\\\vol\\dir..." */
	int n, sel, first, trunc, err, skipped;
	u16 ign[8];                /* key bits ignored until they read 0 once */
	int rep;                   /* how many times the current key has auto-repeated */
} st_t;

/* ---------- small string helpers (no libc) ---------- */
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static char *scpy(char *d, const char *s) { while ((*d = *s++)) d++; return d; }
static char *hexn(char *d, u32 v, int digits) { while (digits--) *d++ = "0123456789ABCDEF"[(v >> (digits * 4)) & 15]; *d = 0; return d; }
static int up(int c) { c &= 0xff; return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static int scmpi(const char *a, const char *b) { for (;; a++, b++) { int x = up(*a), y = up(*b); if (x != y || !x) return x - y; } }
static int ends_with(const char *n, const char *ext)
{
	int a = slen(n), b = slen(ext), i;
	if (a < b) return 0;
	for (i = 0; i < b; i++) if (up(n[a - b + i]) != up(ext[i])) return 0;
	return 1;
}
static char *E(int i) { return SCRATCH + i * ESZ; }

/* ---------- screen ---------- */
/* one text row, padded to COLS with spaces, drawn in a single LCD window */
static void line(int row, const char *s, u16 fg, u16 bg)
{
	char t[COLS]; int c, r, b;
	for (c = 0; c < COLS; c++) t[c] = *s ? *s++ : ' ';
	win(4, 4 + row * 12, COLS * 8, 12);
	for (r = 0; r < 12; r++)
		for (c = 0; c < COLS; c++) {
			unsigned char ch = (unsigned char)t[c];
			unsigned char bits = font8x12[((ch < 0x20 || ch > 0x7e) ? 0 : ch - 0x20) * 12 + r];
			for (b = 7; b >= 0; b--) lw((bits >> b) & 1 ? fg : bg);
		}
}
static void status(const char *s, u16 fg) { line(STATUS_ROW, s, fg, 0); }
static void help(const char *s) { line(HELP_ROW, s, C_DIM, 0); }
static void title(const char *s) { line(TITLE_ROW, s, C_TITLE, 0); }

/* ---------- keys (same scheme as HBL v3: active-high, stale bits ignored until released) ---------- */
#ifndef HOST
static const unsigned char kw[] = { 0, 3, 3, 1, 2, 3, 3, 4 }, kb[] = { 0, 14, 7, 15, 7, 6, 15, 7 };
static int down(st_t *s, int k)
{
	u16 v = KEYSC[kw[k]], m = (u16)(1 << kb[k]);
	s->ign[kw[k]] &= v;
	return (v & m) && !(s->ign[kw[k]] & m);
}
static void os_call_if(u32 addr, u16 a, u16 b, u16 c, u16 d)
{
	const volatile u16 *p = (const volatile u16 *)addr;
	if (p[0] == a && p[1] == b && p[2] == c && p[3] == d) ((void (*)(void))addr)();
}
static void os_wake(void)                   /* C104 OS keypress activity hooks (guarded): undim + restart dim timer */
{
	os_call_if(0x8003fb6c, 0x4f22, 0xb99f, 0x0009, 0x2008);
	os_call_if(0x8003ee4e, 0x4f22, 0xd639, 0x6060, 0xc801);
}
static void keys_start(st_t *s) { int i; u32 d; for (d = 0; d < 0x100000; d++) ; for (i = 0; i < 6; i++) s->ign[i] = KEYSC[i]; s->rep = 0; }
/* waits for a key (K_*) or `secs` seconds idle (K_NONE). Movement keys auto-repeat (s->rep counts repeats);
 * 訳/決定, Left and Right are reported once, after release. */
static int get_key(st_t *s, int secs)
{
	int n = 0, k; u8 last = *RSEC; u32 i;
	for (;;) {
		for (k = K_UP; k <= K_RIGHT; k++) if (down(s, k)) break;
		if (k <= K_RIGHT) break;
		s->rep = 0;
		if (*RSEC != last) { last = *RSEC; if (++n >= secs) return K_NONE; }
	}
	if (!s->rep) os_wake();
	if (k >= K_OK) { while (down(s, k)) ; for (i = 0; i < 0x80000; i++) ; s->rep = 0; return k; }
	for (i = 0; i < (s->rep ? 0x60000u : 0x300000u); i++)
		if (!down(s, k)) { s->rep = 0; for (i = 0; i < 0x40000; i++) ; return k; }
	s->rep++;
	return k;
}
#endif

/* ---------- directory list ---------- */
static int in_vols(const st_t *s) { return s->path[0] == 0; }
static void add(st_t *s, int type, const char *name)
{
	char *e = E(s->n);
	int l = slen(name);
	if (l > ESZ - 3) { type = T_LONG; l = ESZ - 3; }
	e[0] = (char)type; e[ESZ - 1] = 0;
	{ int i; for (i = 0; i < l; i++) e[1 + i] = name[i]; e[1 + l] = 0; }
	s->n++;
}
static int ent_less(const char *a, const char *b)    /* folders first, then name */
{
	int da = a[0] == T_DIR, db = b[0] == T_DIR;
	if (da != db) return da;
	return scmpi(a + 1, b + 1) < 0;
}
static void load_vols(st_t *s)
{
	int i;
	s->n = 0; s->trunc = 0; s->err = 0; s->skipped = 0; s->path[0] = 0;
	for (i = 0; i < NVOL; i++) add(s, T_VOL, vol_name[i]);
	add(s, T_QUIT, "[ Back to launcher ]");
}
/* Skip empty/deleted-looking names, names with control bytes, and repeats. The OS reports the same attrs on the
 * card as on \\drv0 (folders 5, files 1; HW 2026-12-21), so folder = attr & 0x14 everywhere. Names with
 * Shift-JIS bytes are real entries (8.3 aliases of Japanese/long names): kept, shown with '?', sorted last. */
static int non_ascii(const char *n) { for (; *n; n++) if ((unsigned char)*n > 0x7e) return 1; return 0; }
static int name_ok(const char *n)
{
	const unsigned char *p = (const unsigned char *)n;
	if (!*p || *p == 0xe5 || *p == 0x05) return 0;
	for (; *p; p++) if (*p < 0x20 || *p == 0x7f) return 0;
	return 1;
}
static int seen(const st_t *s, const char *name)
{
	int i, l = slen(name);
	if (l > ESZ - 3) return 0;
	for (i = 1; i < s->n; i++) if (!scmpi(E(i) + 1, name)) return 1;
	return 0;
}
static void sort_list(st_t *s)
{
	int i, j;
	for (i = 2; i < s->n; i++)                       /* insertion sort, ".." stays first */
		for (j = i; j > 1 && ent_less(E(j), E(j - 1)); j--) {
			char t[ESZ]; int k;
			for (k = 0; k < ESZ; k++) { t[k] = E(j)[k]; E(j)[k] = E(j - 1)[k]; E(j - 1)[k] = t[k]; }
		}
}

/* ---------- \\sys0, read straight from NOR ----------
 * The OS's findfirst refuses \\sys0 (returns 0x1C on CY104), so EXPLR reads sys0's directory table itself.
 * C104 NOR dump: table at 0x460BB0, 32-byte entries, ends at a 0x00/0xFF byte:
 *   +0 name[16]  +16 u16 id (folder number; 0xFFFF for files)  +18 u16 parent (0xFFFF = root; files: folder id)
 *   +20 u32 NOR offset of the data (files)  +24 u32 size  +28 u32 attr (0x80000316 folder, 0x10C/0x10E/0x50D files)
 * All folders sit in the root (programs, drivers, resources, sys_bin, bmp, font, menu, ...). Only reads NOR memory
 * (uncached 0xA0000000 view); checked against the first entry "programs" + folder attr, else "not recognised". */
#ifndef NOR_PTR
#define NOR_PTR(off) ((const volatile unsigned char *)(0xa0000000u + (off)))
#endif
#define SYS0_DIR 0x460bb0u
#define SYS0_MAX 512
#define ERR_SYS0 0x5359530u                           /* shown as "layout not recognised" */
static u32 be(u32 off, int n) { u32 v = 0; while (n--) v = (v << 8) | *NOR_PTR(off++); return v; }
static int is_sys0(const char *p) { return p[0] == '\\' && p[2] == 's' && p[3] == 'y' && p[4] == 's' && p[5] == '0' && (!p[6] || p[6] == '\\'); }
static int sys0_ok(void)
{
	static const char m[] = "programs";
	int i;
	for (i = 0; i < 9; i++) if (*NOR_PTR(SYS0_DIR + i) != (unsigned char)m[i]) return 0;
	return be(SYS0_DIR + 28, 4) == 0x80000316u;
}
static void sys0_name(u32 e, char *o) { int i; for (i = 0; i < 16; i++) { unsigned char c = *NOR_PTR(e + i); if (!c) break; o[i] = (char)c; } o[i] = 0; }
/* entry address of folder `name` (root) or of file `name` in folder id `dir`; 0 = not found */
static u32 sys0_lookup(const char *name, int dir)
{
	int i; char nm[17];
	for (i = 0; i < SYS0_MAX; i++) {
		u32 e = SYS0_DIR + (u32)i * 32; unsigned char c = *NOR_PTR(e);
		if (c == 0 || c == 0xff) break;
		sys0_name(e, nm);
		if (scmpi(nm, name)) continue;
		if (dir < 0 ? (be(e + 16, 2) != 0xffff && be(e + 18, 2) == 0xffff) : (be(e + 16, 2) == 0xffff && (int)be(e + 18, 2) == dir)) return e;
	}
	return 0;
}
/* "\\sys0\dir\file" -> NOR offset and size. 0 = ok */
static int sys0_find(const char *path, u32 *off, u32 *size)
{
	char dir[24]; const char *p = path + 7; int i = 0; u32 d, f;
	if (!sys0_ok() || !path[6]) return -1;
	while (*p && *p != '\\' && i < 23) dir[i++] = *p++;
	dir[i] = 0;
	if (*p != '\\' || !(d = sys0_lookup(dir, -1)) || !(f = sys0_lookup(p + 1, (int)be(d + 16, 2)))) return -1;
	*off = be(f + 20, 4); *size = be(f + 24, 4);
	return (*off < 0x2000000u && *size <= 0x2000000u - *off) ? 0 : -1;
}
static void load_sys0(st_t *s)
{
	const char *sub = s->path[6] ? s->path + 7 : 0; int i, dir = -1; char nm[17]; u32 d;
	s->n = 0; s->trunc = 0; s->err = 0; s->skipped = 0;
	add(s, T_UP, "..");
	if (!sys0_ok()) { s->err = (int)ERR_SYS0; return; }
	if (sub) { if (!(d = sys0_lookup(sub, -1))) { s->err = -0x21; return; } dir = (int)be(d + 16, 2); }
	for (i = 0; i < SYS0_MAX; i++) {
		u32 e = SYS0_DIR + (u32)i * 32, a, b; unsigned char c = *NOR_PTR(e);
		if (c == 0 || c == 0xff) break;
		a = be(e + 16, 2); b = be(e + 18, 2);
		if (s->n >= MAXE) { s->trunc = 1; break; }
		sys0_name(e, nm);
		if (!sub && a != 0xffff && b == 0xffff) add(s, T_DIR, nm);
		else if (sub && a == 0xffff && (int)b == dir) add(s, T_FILE, nm);
	}
	sort_list(s);
}

static void load_dir(st_t *s)
{
	char pat[180], name[100]; u32 attr; int h = -1, r, guard = 0;
	if (is_sys0(s->path)) { load_sys0(s); return; }
	s->n = 0; s->trunc = 0; s->err = 0; s->skipped = 0;
	add(s, T_UP, "..");
	scpy(scpy(pat, s->path), "\\*.*");
	r = sys_findfirst(pat, &h, name, &attr);
	if (r != 0) { s->err = r ? r : -1; return; }
	do {
		if (name[0] == '.' && (name[1] == 0 || (name[1] == '.' && name[2] == 0))) continue;
		if (s->n >= MAXE) { s->trunc = 1; break; }
		if (!name_ok(name) || seen(s, name)) { s->skipped++; continue; }
		add(s, (attr & 0x14) ? T_DIR : T_FILE, name);
		E(s->n - 1)[ESZ - 1] = (char)attr;
	} while (++guard < 2000 && sys_findnext(h, name, &attr) == 0);
	sys_findclose(h);
	sort_list(s);
}

/* a file opened through the OS, or (mem != 0) a \\sys0 file read straight from NOR at offset mem */
typedef struct { const char *path; int fd; u32 size, mem, pos; } file_t;

static int f_open(file_t *f, const char *path)
{
	int k;
	f->path = path; f->pos = 0; f->mem = 0; f->size = 0;
	if (is_sys0(path)) { f->fd = 0; return sys0_find(path, &f->mem, &f->size) ? -0x21 : 0; }
	f->fd = sys_open(path, 1);
	if (f->fd < 0) return f->fd;
	k = sys_get_filesize(f->fd); f->size = k < 0 ? 0 : (u32)k;
	return 0;
}
static void f_close(file_t *f) { if (!f->mem && f->fd >= 0) sys_close(f->fd); f->fd = -1; }
static int f_read(file_t *f, unsigned char *d, int n)
{
	int i;
	if (!f->mem) return sys_read(f->fd, d, n);
	if (f->pos >= f->size) return 0;
	if ((u32)n > f->size - f->pos) n = (int)(f->size - f->pos);
	for (i = 0; i < n; i++) d[i] = *NOR_PTR(f->mem + f->pos + (u32)i);
	f->pos += (u32)n;
	return n;
}

static void ent_text(const st_t *s, int i, char *o)
{
	const char *e = E(i);
	o[0] = ' '; o[1] = 0;
	switch (e[0]) {
	case T_VOL:  { char *p = scpy(scpy(o + 1, "\\\\"), e + 1); while (p - o < 10) *p++ = ' '; scpy(p, vol_info[i]); break; }
	case T_QUIT: scpy(o + 1, e + 1); break;
	case T_UP:   scpy(o + 1, "..   (up one folder)"); break;
	case T_DIR:  scpy(scpy(o + 1, e + 1), "\\"); break;
	case T_LONG: scpy(scpy(o + 1, e + 1), "~ (name too long)"); break;
	default:     scpy(o + 1, e + 1); break;
	}
	for (; *o; o++) if ((unsigned char)*o > 0x7e) *o = '?';    /* Shift-JIS etc.: no glyphs for it */
	(void)s;
}
static void draw_row(const st_t *s, int r)
{
	int i = s->first + r; char t[COLS + 48];
	if (i >= s->n) { line(LIST_TOP + r, "", C_FG, 0); return; }
	ent_text(s, i, t);
	line(LIST_TOP + r, t, E(i)[0] == T_DIR || E(i)[0] == T_VOL ? C_DIR : E(i)[0] == T_QUIT || E(i)[0] == T_UP ? C_DIM : C_FG,
	     i == s->sel ? C_SEL : 0);
}
static void draw_list(const st_t *s)
{
	int r;
	title(in_vols(s) ? "EXPLR - EX-word file explorer" : s->path);
	for (r = 0; r < LIST_ROWS; r++) draw_row(s, r);
}

static void join(char *d, const char *dir, const char *name) { scpy(scpy(scpy(d, dir), "\\"), name); }

/* status line for the selected entry (opens a file only to read its size) */
static void show_sel(const st_t *s)
{
	char t[COLS + 48], *p = t; const char *e = E(s->sel);
	t[0] = 0;
	if (s->err == (int)ERR_SYS0 && s->sel == 0) { status("\\\\sys0 table not recognised on this firmware (C104 layout only)", C_ERR); return; }
	if (s->err && s->sel == 0) { p = scpy(t, "Can't list this folder (error "); p = hexn(p, (u32)s->err, 8); scpy(p, ")"); status(t, C_ERR); return; }
	if (e[0] == T_FILE) {
		char path[220]; file_t f; int r;
		join(path, s->path, e + 1);
		if ((r = f_open(&f, path)) < 0) { p = scpy(t, "can't open (error "); p = hexn(p, (u32)r, 8); scpy(p, ")"); status(t, C_ERR); return; }
		p = scpy(t, "file, size 0x"); p = hexn(p, f.size, 8);
		if (!f.mem) { p = scpy(p, "  attr 0x"); p = hexn(p, (u8)e[ESZ - 1], 2); }
		if (non_ascii(e + 1)) scpy(p, "  (Japanese name)");
		if (f.mem) { p = scpy(p, "  (NOR 0x"); p = hexn(p, f.mem, 8); scpy(p, ")"); }
		f_close(&f);
		status(t, C_FG);
		return;
	}
	if (e[0] == T_DIR) {
		p = scpy(t, "folder");
		if (!is_sys0(s->path)) { p = scpy(p, "  attr 0x"); p = hexn(p, (u8)e[ESZ - 1], 2); }
		if (non_ascii(e + 1)) scpy(p, "  (Japanese name)");
	}
	else if (e[0] == T_LONG) scpy(t, "name longer than 38 characters, can't open it here");
	if (s->trunc) scpy(t + slen(t), t[0] ? "  (list cut at 160)" : "(list cut at 160)");
	if (s->skipped && !s->trunc) { p = scpy(t + slen(t), t[0] ? "  hid 0x" : "hid 0x"); p = hexn(p, (u32)s->skipped, 2); scpy(p, " bad"); }
	if (!in_vols(s)) {
		p = scpy(t + slen(t), t[0] ? "   item 0x" : "item 0x");
		p = hexn(p, (u32)s->sel, 2); p = scpy(p, "/0x"); hexn(p, (u32)(s->n - 1), 2);
	}
	status(t, C_DIM);
}

/* ---------- file viewer ---------- */
/* read up to n bytes at offset off into BUF. Uses seek; if seek fails, reopens the file and reads forward. */
static int rd_at(file_t *f, u32 off, int n)
{
	if (off >= f->size) return 0;
	if (f->mem) { f->pos = off; return f_read(f, BUF, n); }
	if (sys_seek(f->fd, (int)off, 0) < 0) {
		sys_close(f->fd);
		f->fd = sys_open(f->path, 1);
		if (f->fd < 0) return -1;
		while (off) { int k = off > BUFSZ ? BUFSZ : (int)off, got = sys_read(f->fd, BUF, k); if (got <= 0) return -1; off -= (u32)got; }
	}
	return sys_read(f->fd, BUF, n);
}

static void view_status(const file_t *f, const char *name, int mode, u32 off)
{
	char t[COLS + 48], *p = t;
	p = scpy(p, mode == M_HEX ? "HEX  " : mode == M_TEXT ? "TEXT " : "PIC  ");
	p = scpy(p, "size 0x"); p = hexn(p, f->size, 8);
	p = scpy(p, mode == M_PIC ? "  row 0x" : "  at 0x"); p = hexn(p, off, 8);
	p = scpy(p, "  "); scpy(p, name);
	status(t, C_FG);
}

static void draw_hex(file_t *f, u32 off)
{
	int n = rd_at(f, off, HEX_PAGE), r, i;
	for (r = 0; r < LIST_ROWS; r++) {
		char t[COLS + 8], *p = t; int base = r * 16;
		if (n < 0 && r == 0) { line(LIST_TOP, "read error", C_ERR, 0); continue; }
		if (base >= n) { line(LIST_TOP + r, "", C_FG, 0); continue; }
		p = hexn(p, off + (u32)base, 8); *p++ = ' ';
		for (i = 0; i < 16; i++) {
			if (base + i < n) { p = hexn(p, BUF[base + i], 2); } else { *p++ = ' '; *p++ = ' '; }
			if ((i & 3) == 3) *p++ = ' ';
		}
		for (i = 0; i < 16 && base + i < n; i++) { unsigned char c = BUF[base + i]; *p++ = (c >= 0x20 && c <= 0x7e) ? (char)c : '.'; }
		*p = 0;
		line(LIST_TOP + r, t, C_FG, 0);
	}
}

/* returns the offset just after the last byte shown */
static u32 draw_text(file_t *f, u32 off)
{
	int n = rd_at(f, off, BUFSZ), i = 0, r;
	for (r = 0; r < LIST_ROWS; r++) {
		char t[COLS + 1]; int c = 0;
		while (i < n && c < COLS - 1) {
			unsigned char b = BUF[i];
			if (b == '\n') { i++; break; }
			i++;
			if (b == '\r') continue;
			if (b == '\t') b = ' ';
			if ((b >= 0x81 && b <= 0x9f) || (b >= 0xe0 && b <= 0xfc)) { if (i < n) i++; t[c++] = '.'; continue; }  /* Shift-JIS pair */
			t[c++] = (b >= 0x20 && b <= 0x7e) ? (char)b : '.';
		}
		t[c] = 0;
		line(LIST_TOP + r, t, C_FG, 0);
	}
	return off + (u32)(n > 0 ? i : 0);
}

/* Casio .gra: u16 BE width, u16 BE height, 1 bpp rows padded to bytes, 1 = ink. Draws rows from `top`. */
static int gra_info(file_t *f, int *w, int *h)
{
	if (rd_at(f, 0, 4) != 4) return 0;
	*w = (BUF[0] << 8) | BUF[1]; *h = (BUF[2] << 8) | BUF[3];
	return *w > 0 && *w <= 2048 && *h > 0 && *h <= 4096 && 4u + (u32)((*w + 7) >> 3) * (u32)*h <= f->size;
}
static void draw_pic(file_t *f, int w, int h, int top)
{
	int stride = (w + 7) >> 3, sc = (w <= PIC_W / 2 && h <= PIC_H / 2) ? 2 : 1;
	int vw = w * sc > PIC_W ? PIC_W : w * sc, vis = (sc == 2 ? PIC_H / 2 : PIC_H), y, x, have = 0, pos = 0, k;
	int x0 = 4 + ((PIC_W - vw) >> 1);
	fill(0, PIC_Y, 528, PIC_H, C_DIM);
	if (rd_at(f, 4 + (u32)top * (u32)stride, 0) < 0) return;          /* position only */
	for (y = 0; y < vis && top + y < h; y++) {
		if (have - pos < stride) {                                   /* refill: keep the partial row */
			int keep = have - pos, got;
			for (k = 0; k < keep; k++) BUF[k] = BUF[pos + k];
			got = f_read(f, BUF + keep, BUFSZ - keep);
			have = keep + (got > 0 ? got : 0); pos = 0;
			if (have < stride) break;
		}
		for (k = 0; k < sc; k++) {
			win((u16)x0, (u16)(PIC_Y + y * sc + k), (u16)vw, 1);
			for (x = 0; x < vw; x++) { int sx = sc == 2 ? x >> 1 : x; lw((BUF[pos + (sx >> 3)] >> (7 - (sx & 7))) & 1 ? 0x0000 : 0xffff); }
		}
		pos += stride;
	}
}

static void view_file(st_t *s, const char *name)
{
	char path[220]; file_t f; int mode, w = 0, h = 0, isgra, k, step;
	u32 off = 0, next = 0, hist[16]; int nh = 0;
	join(path, s->path, name);
	if ((k = f_open(&f, path)) < 0) { char t[64], *p = scpy(t, "can't open (error "); p = hexn(p, (u32)k, 8); scpy(p, ")"); status(t, C_ERR); return; }
	isgra = gra_info(&f, &w, &h);
	mode = isgra ? M_PIC : M_HEX;
	title(path);
	help("Up/Down/Page: scroll  Right: HEX/TEXT/PIC  Left or YAKU: close");
	for (;;) {
		if (mode == M_HEX) draw_hex(&f, off);
		else if (mode == M_TEXT) next = draw_text(&f, off);
		else draw_pic(&f, w, h, (int)off);
		view_status(&f, name, mode, off);
		if (f.fd < 0) break;
		k = get_key(s, IDLE_S);
		if (k == K_NONE || k == K_LEFT || k == K_OK) break;
		step = s->rep > 20 ? 64 : s->rep > 8 ? 8 : 1;
		if (k == K_RIGHT) {
			mode = mode == M_HEX ? M_TEXT : (mode == M_TEXT && isgra) ? M_PIC : M_HEX;
			off = 0; nh = 0;
			if (mode == M_PIC) fill(0, PIC_Y, 528, PIC_H, 0);
			continue;
		}
		if (mode == M_HEX) {
			u32 last = f.size > HEX_PAGE ? ((f.size - HEX_PAGE + 15) & ~15u) : 0, d;
			d = (k == K_UP || k == K_DOWN) ? 16u * (u32)step : (u32)HEX_PAGE * (u32)step;
			if (k == K_UP || k == K_PGUP) off = off > d ? off - d : 0;
			else off = off + d < last ? off + d : last;
		} else if (mode == M_TEXT) {
			if (k == K_DOWN || k == K_PGDN) { if (next < f.size && next > off) { hist[nh & 15] = off; nh++; off = next; } }
			else { if (nh > 0) { nh--; off = hist[nh & 15]; } else off = 0; }
		} else {
			int sc = (w <= PIC_W / 2 && h <= PIC_H / 2) ? 2 : 1, vis = (sc == 2 ? PIC_H / 2 : PIC_H), d = (k == K_UP || k == K_DOWN) ? 16 : vis;
			int last = h > vis ? h - vis : 0, o = (int)off;
			if (k == K_UP || k == K_PGUP) o = o > d ? o - d : 0; else o = o + d < last ? o + d : last;
			if ((u32)o == off) continue;
			off = (u32)o;
		}
	}
	f_close(&f);
	fill(0, PIC_Y, 528, PIC_H, 0);                   /* clear picture margins before the list comes back */
}

#ifdef EXPLR_COPY
/* copies the selected file to \\crd0\<8.3 name>. Never overwrites. Returns after showing the result. */
static void copy_to_card(st_t *s, const char *name)
{
	char src[220], dst[32], t[COLS + 48], *p; const char *dot = 0, *q; int i, in, out, k; u32 size, done = 0; file_t f;
	if (s->path[2] == 'c' && s->path[3] == 'r' && s->path[4] == 'd') { status("This file is already on the card.", C_ERR); return; }
	for (q = name; *q; q++) if (*q == '.') dot = q;
	p = scpy(dst, "\\\\crd0\\");
	for (q = name, i = 0; *q && q != dot && i < 8; q++) if (*q != ' ') { *p++ = (char)up(*q); i++; }
	if (dot) { *p++ = '.'; for (q = dot + 1, i = 0; *q && i < 3; q++, i++) *p++ = (char)up(*q); }
	*p = 0;
	join(src, s->path, name);
	in = sys_open(dst, 1);
	if (in >= 0) { sys_close(in); p = scpy(t, "Already on the card, not copied: "); scpy(p, dst); status(t, C_ERR); return; }
	p = scpy(t, "Copy to "); p = scpy(p, dst); scpy(p, " ?  YAKU = yes, other key = no");
	status(t, C_DIR);
	if (get_key(s, 30) != K_OK) { status("Not copied.", C_DIM); return; }
	if (f_open(&f, src) < 0) { status("Can't open the file.", C_ERR); return; }
	size = f.size;
	sys_create(dst, 1);
	out = sys_open(dst, 2);
	if (out < 0) { f_close(&f); status("Can't create the file on the card.", C_ERR); return; }
	while (done < size) {
		int got = f_read(&f, BUF, size - done > BUFSZ ? BUFSZ : (int)(size - done));
		if (got <= 0 || sys_write(out, BUF, got) != got) break;
		done += (u32)got;
		p = scpy(t, "Copying... 0x"); p = hexn(p, done, 8); p = scpy(p, " / 0x"); hexn(p, size, 8);
		status(t, C_DIR);
	}
	f_close(&f); sys_close(out);
	out = sys_open(dst, 1);
	k = out >= 0 ? sys_get_filesize(out) : -1;
	if (out >= 0) sys_close(out);
	if (done == size && (u32)k == size) { p = scpy(t, "Copied to "); p = scpy(p, dst); p = scpy(p, ", 0x"); hexn(p, size, 8); scpy(t + slen(t), " bytes"); status(t, C_OK); }
	else { p = scpy(t, "Copy FAILED at 0x"); p = hexn(p, done, 8); scpy(p, " (partial file left on the card)"); status(t, C_ERR); }
}
#endif

static void list_help(const st_t *s)
{
#ifdef EXPLR_COPY
	help(in_vols(s) ? "Up/Down: choose  YAKU/Right: open" : "YAKU: open  Right: copy file to card  Left: back");
#else
	help(in_vols(s) ? "Up/Down: choose  YAKU/Right: open" : "Up/Down/Page: choose  YAKU/Right: open  Left: back");
#endif
}

static void go_up(st_t *s)
{
	char leaf[ESZ]; int i, cut = -1;
	for (i = 2; s->path[i]; i++) if (s->path[i] == '\\') cut = i;
	if (cut < 0) {                                   /* volume root -> volume list, cursor on that volume */
		scpy(leaf, s->path + 2);
		load_vols(s);
		for (i = 0; i < NVOL; i++) if (!scmpi(vol_name[i], leaf)) s->sel = i;
		return;
	}
	{ int l = slen(s->path + cut + 1); if (l > ESZ - 3) l = 0; for (i = 0; i < l; i++) leaf[i] = s->path[cut + 1 + i]; leaf[l] = 0; }
	s->path[cut] = 0;
	load_dir(s);
	for (i = 1; i < s->n; i++) if (!scmpi(E(i) + 1, leaf)) s->sel = i;
}

int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	st_t S, *s = &S; int k, redraw = 1, old, keep = 0;
	(void)os_arg; (void)dispatcher;
	fill(0, 0, 528, 320, 0);
	load_vols(s);
	s->sel = 0; s->first = 0;
	keys_start(s);
	for (;;) {
		if (s->sel >= s->n) s->sel = s->n - 1;
		if (s->sel < s->first) { s->first = s->sel; redraw = 1; }
		if (s->sel >= s->first + LIST_ROWS) { s->first = s->sel - LIST_ROWS + 1; redraw = 1; }
		if (redraw) { draw_list(s); list_help(s); line(1, "", C_FG, 0); redraw = 0; }
		if (!keep) show_sel(s);      /* keep a copy result on screen until the next key */
		keep = 0;
		old = s->sel;
		k = get_key(s, IDLE_S);
		if (k == K_NONE) return -2;
		switch (k) {
		case K_UP:   s->sel = s->sel > 0 ? s->sel - 1 : s->n - 1; break;
		case K_DOWN: s->sel = s->sel < s->n - 1 ? s->sel + 1 : 0; break;
		case K_PGUP: s->sel = s->sel > LIST_ROWS ? s->sel - LIST_ROWS : 0; break;
		case K_PGDN: s->sel = s->sel + LIST_ROWS < s->n ? s->sel + LIST_ROWS : s->n - 1; break;
		case K_LEFT:
			if (in_vols(s)) s->sel = s->n - 1;       /* jump to "Back to launcher" */
			else { go_up(s); s->first = 0; redraw = 1; }
			break;
		case K_OK: case K_RIGHT: {
			const char *e = E(s->sel);
			if (e[0] == T_QUIT) return -2;
			if (e[0] == T_VOL) { scpy(scpy(s->path, "\\\\"), vol_name[s->sel]); load_dir(s); s->sel = s->first = 0; redraw = 1; }
			else if (e[0] == T_UP) { go_up(s); s->first = 0; redraw = 1; }
			else if (e[0] == T_DIR) {
				if (slen(s->path) + slen(e + 1) + 2 < (int)sizeof S.path - 8) { scpy(scpy(s->path + slen(s->path), "\\"), e + 1); load_dir(s); s->sel = s->first = 0; redraw = 1; }
				else status("Path too long.", C_ERR);
			}
			else if (e[0] == T_FILE) {
#ifdef EXPLR_COPY
				if (k == K_RIGHT) { copy_to_card(s, e + 1); keep = 1; continue; }
#endif
				view_file(s, e + 1); redraw = 1;
			}
			break;
		}
		}
		if (!redraw && old != s->sel && s->sel >= s->first && s->sel < s->first + LIST_ROWS) {
			draw_row(s, old - s->first); draw_row(s, s->sel - s->first);
		}
	}
}
