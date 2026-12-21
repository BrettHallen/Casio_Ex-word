/*
 * NOR Patch v1.1: Test Menu "OS UPDATE" payload (UPDADN2/3.BIN) that replaces
 * ONE built-in plugin file of an XD-A4800 (CY104) firmware with a plugin image
 * from the SD card. The target is chosen at build time (-DTGT_<name>, see the
 * table below): default dap412.dca (add-in content only), or the plugin of
 * one built-in dictionary (cap026/cap034/cap035/cj136m). Every target lies
 * inside a single 128 KB erase sector.
 *
 * Other units: build with -DUNIT_HDR='"unit_<model>.h"', a header made from
 * that unit's verified dump by tools/find_slots.py (guard, sector size, targets).
 *
 * Before touching flash it checks: BIOS CRC + R header (C104), the sys0
 * directory entry, that the rest of the sector matches the verified dump
 * (CRC), that the slot holds a plugin, that PATCH.BIN is a CASIODICPLUGIN10
 * image that fits. It saves the original 128 KB sector to PATCHLOG.BIN on
 * the SD card and reads it back. Built with DRYRUN=1 it stops there.
 * The WRITE build then waits for YAKU/KETTEI held 3 s, erases that one
 * sector, programs it, verifies through the uncached window, retries once,
 * and if that fails writes the original sector back.
 *
 * Nothing outside the target's sector is ever erased or programmed. No chip
 * erase command exists in this program. SD/FAT/BIOS code = NOR SD Dump v3.0.
 *
 * To undo: put the original slot bytes in PATCH.BIN (tools/make_restore.py)
 * and run the WRITE build again.
 */
#include "font8x12.h"
#ifdef HOSTTEST
#include "host_shim.h"
#endif

#define VERSION   "NOR Patch v1.1"

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef unsigned long  uptr;

#ifndef HOSTTEST
#define HANG()          for (;;)
#define NOR_BASE        0x80000000UL
#endif
#define NORP(off)       ((const volatile u8 *)(NOR_BASE + (uptr)(off)))
#define LOG_SECTORS     16               /* 8 KB of log at the end of the file */
#define SCAN_LIMIT      0x04000000UL     /* sectors = 32 GB, the SDHC maximum */
#define SCAN_CHUNK      64               /* sectors per raw read while searching */
#define WR_CHUNK        16               /* sectors per raw write */

/*
 * BIOS routines. v3.0 no longer hard-codes the CY102 addresses: it finds each
 * routine in the unit's own BIOS (NOR 0..0x20000) by a 32-byte masked
 * signature taken from the CY102 BIOS (bios_sigs.h). Order of sigs[]:
 * 0 init, 1 open, 2 close, 3 read, 4 mount, 5 fat_open, 6 sd_read, 7 sd_write.
 * Checked offline on the dictdump CY102/113/126 (DP5), CY167/197 (DP6) and
 * CY405/413 (XD-D) BIOSes: every signature matches exactly once in each.
 */
static u32 fo[8];                 /* routine offsets in the NOR */
static u32 g_powered, g_type;     /* BIOS globals, decoded from sd_read's literals */
static volatile u8 g_dummy;
#ifndef HOSTTEST
#define FN(i)            (NOR_BASE + fo[i])
#define bios_sd_fs_init  ((void (*)(void))FN(0))
#define bios_open        ((int (*)(const char *, int))FN(1))
#define bios_close       ((int (*)(int))FN(2))
#define bios_read        ((int (*)(int, void *, int))FN(3))
#define bios_mount       ((int (*)(int))FN(4))
#define bios_fat_open    ((int (*)(const char *, int, int))FN(5))
#define bios_sd_read     ((int (*)(u32, u32, void *))FN(6))
#define bios_sd_write    ((int (*)(u32, u32, const void *))FN(7))
#define BIOS_SD_POWERED  (*(volatile u8 *)(g_powered ? g_powered : (uptr)&g_dummy))
#define BIOS_SD_TYPE     (*(volatile u8 *)(g_type ? g_type : (uptr)&g_dummy))   /* 2 = SDHC */
#define SD_INFO1         (*(volatile u16 *)0xa4cf001c)
#endif

/* ------------------------------------------------------------------ */

void *memcpy(void *d, const void *s, unsigned int n)
{
	u8 *dp = d; const u8 *sp = s;
	while (n--) *dp++ = *sp++;
	return d;
}

void *memset(void *d, int c, unsigned int n)
{
	u8 *dp = d;
	while (n--) *dp++ = (u8)c;
	return d;
}

static int mem_eq(const void *a, const void *b, u32 n)
{
	const u8 *x = a, *y = b;
	while (n--) if (*x++ != *y++) return 0;
	return 1;
}

static void copy_words(u32 *d, const volatile u32 *s, u32 nwords)
{
	while (nwords--) *d++ = *s++;
}

/* ------------------------------------------------------------------ */
/* LCD (libdataplus lcdc.c approach, 528x320 RGB565)                   */

#ifndef HOSTTEST
static volatile u16 *const LCDC  = (volatile u16 *)0xb4000000;
static volatile u8  *const PORTR = (volatile u8  *)0xa405013c;
#endif

#define LCD_W   528
#define LCD_H   320
#define COLS    (LCD_W / 8)
#define ROWS    (LCD_H / 12)
#define WHITE   0xffff
#define BLACK   0x0000
#define RED     0xf800
#define BLUE    0x001f
#define GREEN   0x03e0

#ifndef HOSTTEST
static void lcd_word(u16 v)
{
	*LCDC = v;
	__asm__ volatile (".word 0x00ab");  /* synco */
}

static void lcd_cmd(u16 c)
{
	*PORTR = *PORTR & 0xef;
	__asm__ volatile (".word 0x00ab");
	*LCDC = c;
	__asm__ volatile (".word 0x00ab");
	*PORTR = *PORTR | 0x10;
	__asm__ volatile (".word 0x00ab");
}

static void lcd_window(u16 x, u16 y, u16 w, u16 h)
{
	u16 x2 = x + w - 1;
	u16 y1 = y + 0x28;
	u16 y2 = y1 + h - 1;
	lcd_cmd(0x2a);
	lcd_word(x >> 8); lcd_word(x & 0xff);
	lcd_word(x2 >> 8); lcd_word(x2 & 0xff);
	lcd_cmd(0x2b);
	lcd_word(y1 >> 8); lcd_word(y1 & 0xff);
	lcd_word(y2 >> 8); lcd_word(y2 & 0xff);
	lcd_cmd(0x2c);
}
#endif

static void lcd_fill(u16 x, u16 y, u16 w, u16 h, u16 color)
{
	u32 n = (u32)w * h;
	lcd_window(x, y, w, h);
	while (n--) lcd_word(color);
}

static void lcd_char(int col, int r, char c, u16 fg, u16 bg)
{
	const u8 *g;
	int y, x;
	if (col >= COLS || r >= ROWS) return;
	if (c < 0x20 || c > 0x7e) c = ' ';
	g = &font8x12[(c - 0x20) * 12];
	lcd_window(col * 8, r * 12, 8, 12);
	for (y = 0; y < 12; y++)
		for (x = 7; x >= 0; x--)
			lcd_word((g[y] >> x) & 1 ? fg : bg);
}

/* ------------------------------------------------------------------ */
/* console: scrolling screen (rows 0..ROWS-2) + log buffer;            */
/* the bottom row is a status line that is not logged                  */

#define CROWS (ROWS - 1)

static char logbuf[LOG_SECTORS * 512];
static u32  loglen;
static int  row;
static u16  fg = BLACK;
static char line[80];
static int  linelen;
static char scr[CROWS][COLS];
static u16  scr_fg[CROWS];

static void put_c(char c) { if (linelen < (int)sizeof(line) - 1) line[linelen++] = c; }
static void put_s(const char *s) { while (*s) put_c(*s++); }

static void put_hex(u32 v, int digits)
{
	static const char hx[] = "0123456789ABCDEF";
	while (digits--) put_c(hx[(v >> (digits * 4)) & 0xf]);
}

static void put_dec(u32 v)
{
	char tmp[11];
	int n = 0;
	do { tmp[n++] = '0' + (v % 10); v /= 10; } while (v);
	while (n--) put_c(tmp[n]);
}

static void put_int(int v)
{
	if (v < 0) { put_c('-'); put_dec((u32)(-v)); }
	else put_dec((u32)v);
}

static void draw_row(int r)
{
	int i;
	for (i = 0; i < COLS; i++)
		lcd_char(i, r, scr[r][i], scr_fg[r], WHITE);
}

static void endl(void)
{
	int i, r;
	if (row >= CROWS) {
		for (r = 1; r < CROWS; r++) {
			memcpy(scr[r - 1], scr[r], COLS);
			scr_fg[r - 1] = scr_fg[r];
		}
		row = CROWS - 1;
	}
	for (i = 0; i < COLS; i++)
		scr[row][i] = i < linelen ? line[i] : ' ';
	scr_fg[row] = fg;
	row++;
	if (row == CROWS)
		for (r = 0; r < CROWS; r++) draw_row(r);
	else
		draw_row(row - 1);
	for (i = 0; i < linelen && loglen < sizeof(logbuf) - 2; i++)
		logbuf[loglen++] = line[i];
	if (loglen < sizeof(logbuf) - 2) {
		logbuf[loglen++] = '\r';
		logbuf[loglen++] = '\n';
	}
	linelen = 0;
}

static void say(const char *s) { put_s(s); endl(); }
static void say_c(u16 c, const char *s) { u16 o = fg; fg = c; say(s); fg = o; }

/* status line: whatever is in `line`, drawn on the bottom row, not logged */
static void status(u16 c)
{
	int i;
	for (i = 0; i < COLS; i++)
		lcd_char(i, ROWS - 1, i < linelen ? line[i] : ' ', c, WHITE);
	linelen = 0;
}

/* ------------------------------------------------------------------ */

#ifndef HOSTTEST
static volatile u8  *const RSECCNT = (volatile u8 *)0xa413fec2;
static volatile u16 *const KEYSC   = (volatile u16 *)0xa44b0000;
#endif

unsigned long upd_regs[3];   /* r4, r5, SR at entry (set by start.S) */

static u32 crc_table[256];

static void crc_init(void)
{
	u32 i, c;
	int k;
	for (i = 0; i < 256; i++) {
		c = i;
		for (k = 0; k < 8; k++)
			c = (c >> 1) ^ (0xedb88320UL & (0 - (c & 1)));
		crc_table[i] = c;
	}
}

static u32 crc_update(u32 crc, const volatile u8 *p, u32 n)
{
	while (n--)
		crc = crc_table[(crc ^ *p++) & 0xff] ^ (crc >> 8);
	return crc;
}

struct dics_r {                 /* CASIODICS..R header, big endian */
	char sig[12];
	char model[4];
	u32  magic;             /* 0x55AAAA55 */
	u32  flash_size;
	u32  block_size;
};

static void put_ascii(const volatile char *s, int n)
{
	while (n--) { char c = *s++; put_c(c >= 0x20 && c < 0x7f ? c : '.'); }
}

/* ------------------------------------------------------------------ */
/* BIOS routine search                                                 */

#include "bios_sigs.h"


static u32 be16n(u32 off) { return ((u32)NORP(off)[0] << 8) | NORP(off)[1]; }

/* value loaded by a "mov.l @(disp,pc),Rn" at NOR offset off, or 0 */
static u32 movl_lit(u32 off)
{
	u32 insn = be16n(off), lit;
	if ((insn >> 12) != 0xd) return 0;
	lit = ((off + 4) & ~3UL) + (insn & 0xff) * 4;
	return (be16n(lit) << 16) | be16n(lit + 2);
}

static int find_bios_routines(void)
{
	int i, k, n, bad = 0;
	u32 a, found = 0;
	for (i = 0; i < NSIG; i++) {
		n = 0;
		for (a = 0x1000; a + SIGLEN <= 0x20000; a += 2) {
			const volatile u8 *p = NORP(a);
			for (k = 0; k < SIGLEN; k++)
				if ((p[k] & sigs[i].m[k]) != (sigs[i].b[k] & sigs[i].m[k]))
					break;
			if (k == SIGLEN) { n++; found = a; }
		}
		put_s("  "); put_s(sigs[i].name); put_s(" ");
		if (n == 1) {
			fo[i] = found;
			put_hex(0x80000000UL + found, 8);
		} else {
			put_s(n ? "MATCHED " : "NOT FOUND "); if (n) { put_dec(n); put_s(" TIMES"); }
			bad = 1;
		}
		if (i & 1 || i == NSIG - 1) endl(); else put_s("   ");
	}
	if (!bad) {
		g_powered = movl_lit(fo[6] + 0x18);
		g_type = movl_lit(fo[6] + 0x52);
		put_s("  SD flags at 0x"); put_hex(g_powered, 8); put_s(" / 0x"); put_hex(g_type, 8); endl();
		if ((g_powered >> 24) != 0x8c || (g_type >> 24) != 0x8c) {
			g_powered = g_type = 0;
			say("  (flag addresses look wrong: not shown)");
		}
	}
	return bad ? -1 : 0;
}

/* ------------------------------------------------------------------ */
/* placeholder tags                                                    */

static const char TAG[16] = { 'E','X','W','N','O','R','D','U','M','P','-','S','L','O','T','1' };
static u8  nonce[8];
static u32 total_sectors;
static u32 card_end = SCAN_LIMIT;     /* lowered when a read past the end fails */

static u32 scanbuf[SCAN_CHUNK * 128];   /* 32 KB */
static u32 databuf[WR_CHUNK * 128];     /* 8 KB */
static u32 checkbuf[WR_CHUNK * 128];    /* 8 KB */

static u32 be32(const void *p)
{
	const u8 *b = p;
	return ((u32)b[0] << 24) | ((u32)b[1] << 16) | ((u32)b[2] << 8) | b[3];
}

static int tag_ok(const u32 *sec, u32 idx)
{
	return mem_eq(sec, TAG, 16) && mem_eq(sec + 4, nonce, 8) &&
	       be32(sec + 6) == idx && be32(sec + 7) == total_sectors;
}

static int sd_read(u32 lba, u32 n, void *buf)
{
	int r = -1, t;
	for (t = 0; t < 3 && r != 0; t++)
		r = bios_sd_read(lba, n, buf);
	return r;
}

/* search [from, to) for the sector holding tag `idx`; -1 if not found
 * (a read error is taken as the end of the card) */
static long find_tag_range(u32 idx, u32 from, u32 to)
{
	u32 lba, k, n;
	int r;
	for (lba = from; lba < to; lba += n) {
		n = to - lba;
		if (n > SCAN_CHUNK) n = SCAN_CHUNK;
		if ((lba & 0x3fff) < n) {
			put_s("Searching for PATCHLOG.BIN sectors... "); put_dec(lba >> 11);
			put_s(" MB"); status(BLUE);
		}
		r = sd_read(lba, n, scanbuf);
		if (r != 0) {
			/* probably the end of the card: go sector by sector */
			for (k = 0; k < n; k++) {
				if (sd_read(lba + k, 1, scanbuf) != 0) {
					card_end = lba + k;
					return -1;
				}
				if (tag_ok(scanbuf, idx))
					return (long)(lba + k);
			}
			continue;
		}
		for (k = 0; k < n; k++)
			if (tag_ok(scanbuf + k * 128, idx))
				return (long)(lba + k);
	}
	return -1;
}

/* find tag `idx` searching forward from `from`, wrapping round to sector 0
 * (FAT allocators wrap round too) */
static long find_tag(u32 idx, u32 from)
{
	long r;
	if (from >= card_end) from = 0;
	r = find_tag_range(idx, from, card_end);
	if (r < 0 && from > 0)
		r = find_tag_range(idx, 0, from);
	return r;
}

/* ------------------------------------------------------------------ */
/* locate PATCHLOG.BIN by reading the FAT structures ourselves (raw reads) */

static u32 le16(const u8 *p) { return p[0] | ((u32)p[1] << 8); }
static u32 le32(const u8 *p) { return le16(p) | (le16(p + 2) << 16); }

static int dir_find(const u8 *sec, u32 *clus)
{
	int e;
	for (e = 0; e < 16; e++) {
		const u8 *d = sec + e * 32;
		if (d[0] == 0) return -1;                       /* end of directory */
		if (d[0] == 0xe5 || d[11] == 0x0f || (d[11] & 0x18)) continue;
		if (mem_eq(d, "PATCHLOGBIN", 11)) {
			*clus = (le16(d + 20) << 16) | le16(d + 26);
			return 1;
		}
	}
	return 0;
}

/* returns the SD sector of PATCHLOG.BIN's first cluster if its tag checks out, else -1 */
static long fat_locate(void)
{
	u8 *b = (u8 *)checkbuf;
	u32 part = 0, rsvd, nfats, fatsz, rootent, spc, rootdir, data, clus = 0, c, i, k;
	int found = 0;

	if (sd_read(0, 1, b) != 0) { say("  FAT: can't read sector 0"); return -1; }
	put_s("  sector 0: sig "); put_hex(b[510], 2); put_hex(b[511], 2);
	if (b[510] != 0x55 || b[511] != 0xaa) { put_s(" (no MBR/boot signature)"); endl(); return -1; }
	if (!(le16(b + 11) == 512 && (b[0] == 0xeb || b[0] == 0xe9))) {
		part = le32(b + 446 + 8);
		put_s("  MBR, partition 1 type 0x"); put_hex(b[446 + 4], 2);
		put_s(" at sector "); put_dec(part);
		if (sd_read(part, 1, b) != 0) { endl(); say("  FAT: can't read boot sector"); return -1; }
	} else {
		put_s("  no MBR (boot sector at 0)");
	}
	endl();
	spc = b[13]; rsvd = le16(b + 14); nfats = b[16]; rootent = le16(b + 17);
	fatsz = le16(b + 22) ? le16(b + 22) : le32(b + 36);
	if (le16(b + 11) != 512 || spc == 0 || nfats == 0 || fatsz == 0) {
		say("  FAT: boot sector not understood"); return -1;
	}
	rootdir = (rootent * 32 + 511) / 512;
	data = part + rsvd + nfats * fatsz + rootdir;
	put_s("  FAT"); put_s(rootent ? "16" : "32"); put_s(": "); put_dec(spc);
	put_s(" sect/cluster, data starts at sector "); put_dec(data); endl();

	if (rootent) {                                          /* FAT16 root */
		for (i = 0; i < rootdir && !found; i++) {
			if (sd_read(part + rsvd + nfats * fatsz + i, 1, b) != 0) return -1;
			found = dir_find(b, &clus);
			if (found < 0) break;
		}
	} else {                                                /* FAT32 root chain */
		c = le32(b + 44);
		for (k = 0; k < 64 && c >= 2 && c < 0x0ffffff8UL && found == 0; k++) {
			for (i = 0; i < spc && found == 0; i++) {
				if (sd_read(data + (c - 2) * spc + i, 1, b) != 0) return -1;
				found = dir_find(b, &clus);
			}
			if (found) break;
			if (sd_read(part + rsvd + (c * 4) / 512, 1, b) != 0) return -1;
			c = le32(b + (c * 4) % 512) & 0x0fffffffUL;
		}
	}
	if (found != 1 || clus < 2) { say("  FAT: PATCHLOG.BIN not in the root directory"); return -1; }
	c = data + (clus - 2) * spc;
	put_s("  FAT: PATCHLOG.BIN cluster "); put_dec(clus); put_s(" = sector "); put_dec(c);
	if (sd_read(c, 1, b) == 0 && tag_ok(checkbuf, 0)) {
		put_s(" (tag OK)"); endl();
		return (long)c;
	}
	put_s(" (tag NOT found: "); put_ascii((const char *)b, 16); put_c(')'); endl();
	return -1;
}

/* fill databuf with the contents for file sectors idx .. idx+n-1 */
static u32 g_orig[0x20000 / 4];        /* original target sector (backup) */
static void fill_data(u32 idx, u32 n, u32 nor_sectors)
{
	u32 k;
	for (k = 0; k < n; k++) {
		u32 s = idx + k;
		u32 *d = databuf + k * 128;
		if (s < nor_sectors) {
			copy_words(d, (const volatile u32 *)((const u8 *)g_orig + s * 512), 128);
		} else {
			u32 off = (s - nor_sectors) * 512, i;
			for (i = 0; i < 512; i++)
				((u8 *)d)[i] = off + i < loglen ? logbuf[off + i] : 0;
		}
	}
}

/*
 * Write file sectors [first, last) . *lba is where sector `first` lives.
 * Each chunk's tags are checked right before it is written, and the chunk is
 * read back and compared afterwards. Returns 0 on success.
 */
static int write_range(u32 first, u32 last, u32 *lba, u32 nor_sectors, u32 *crc)
{
	u32 idx = first, n, good, k;
	int r, t;
	u8 sec_last = *RSECCNT;
	u32 secs = 0;

	while (idx < last) {
		n = last - idx;
		if (n > WR_CHUNK) n = WR_CHUNK;
		if (*lba + n > card_end)
			n = *lba < card_end ? card_end - *lba : 0;
		while (n > 0 && sd_read(*lba, n, checkbuf) != 0) {
			if (n == 1) {                     /* past the end of the card */
				card_end = *lba;
				n = 0;
			} else {
				n = 1;
			}
		}
		for (good = 0; good < n; good++)
			if (!tag_ok(checkbuf + good * 128, idx + good))
				break;
		if (good == 0) {
			/* file is fragmented here: look for the next piece */
			long nl = find_tag(idx, *lba + 1);
			if (nl < 0) {
				put_s("Can't find placeholder sector "); put_dec(idx); endl();
				return -2;
			}
			put_s("  file continues at sector "); put_dec((u32)nl);
			put_s(" (index "); put_dec(idx); put_c(')'); endl();
			*lba = (u32)nl;
			continue;
		}
		fill_data(idx, good, nor_sectors);
		for (t = 0; t < 3; t++) {
			r = bios_sd_write(*lba, good, databuf);
			if (r == 0 && sd_read(*lba, good, checkbuf) == 0 &&
			    mem_eq(checkbuf, databuf, good * 512))
				break;
		}
		if (t == 3) {
			put_s("Write/verify failed at sector "); put_dec(*lba);
			put_s(" err "); put_int(r); endl();
			return -3;
		}
		for (k = 0; k < good; k++)
			if (idx + k < nor_sectors)
				*crc = crc_update(*crc, (u8 *)(databuf + k * 128), 512);
		idx += good;
		*lba += good;
		if (*RSECCNT != sec_last) { sec_last = *RSECCNT; secs++; }
		if ((idx & 0x3ff) < WR_CHUNK || idx == last) {
			put_s("Writing: "); put_dec(idx >> 11); put_s(" / ");
			put_dec(last >> 11); put_s(" MB  ("); put_dec(idx * 100 / last);
			put_s("%)  "); put_dec(secs); put_s(" s"); status(BLUE);
		}
	}
	return 0;
}

/* ------------------------------------------------------------------ */




/* ------------------------------------------------------------------ */
/* target: one built-in plugin file in the sys0 file system            */

#if defined(UNIT_HDR)
/* Another unit: guard + targets come from a header generated from that unit's
 * verified dump by tools/find_slots.py (e.g. -DUNIT_HDR='"unit_c468.h"'). */
#include UNIT_HDR
#else
/* XD-A4800 (CY104), the default unit */
#define UNIT_MODEL    "C104"
#define UNIT_BIOS_CRC 0xB4E2DDEDUL
#define UNIT_RSIG     "CASIODICS04R"
#define UNIT_HALT     "v1 supports only the XD-A4800 (C104). Nothing written."
#define SECT_SIZE     0x20000UL            /* S29GL256P: 256 x 128 KB */
/* targets: build with -DTGT_<name>; values from the verified C104_NOR.BIN */
#if defined(TGT_cap026)          /* plugin of built-in cj109 only */
#define TGT_NAME      "cap026.dca"
#define TGT_ADDR      0x0061a000UL
#define TGT_SIZE      0x00004bfcUL
#define TGT_SECT      0x00600000UL
#define TGT_CRC_OUT   0xA0AEF15DUL
#elif defined(TGT_cap034)        /* plugin of built-in cj179 only */
#define TGT_NAME      "cap034.dca"
#define TGT_ADDR      0x0062e000UL
#define TGT_SIZE      0x00005e3cUL
#define TGT_SECT      0x00620000UL
#define TGT_CRC_OUT   0xB13CAEF5UL
#elif defined(TGT_cap035)        /* plugin of built-in cj013 only */
#define TGT_NAME      "cap035.dca"
#define TGT_ADDR      0x00634000UL
#define TGT_SIZE      0x00004cdeUL
#define TGT_SECT      0x00620000UL
#define TGT_CRC_OUT   0xA0D3DED9UL
#elif defined(TGT_cj136m)        /* plugin of built-in cj136 only */
#define TGT_NAME      "cj136m.dca"
#define TGT_ADDR      0x004a8000UL
#define TGT_SIZE      0x00005a4cUL
#define TGT_SECT      0x004a0000UL
#define TGT_CRC_OUT   0x2FD3429EUL
#else                            /* default: dap412 (add-in content only) */
#define TGT_NAME      "dap412.dca"
#define TGT_ADDR      0x00e02000UL
#define TGT_SIZE      0x000179c8UL
#define TGT_SECT      0x00e00000UL
#define TGT_CRC_OUT   0x12E73C6EUL
#endif
#endif /* UNIT_HDR */
#define FS_DIR_START  0x00460000UL
#define FS_DIR_END    0x00463000UL
#define MIN_PATCH_OFF 0x00468000UL         /* never touch anything below the plugin area */
#define BACKUP_SECTORS (SECT_SIZE / 512)

#ifndef DRYRUN
#define DRYRUN 1
#endif

static u32 g_new[SECT_SIZE / 4];           /* sector as it should be after the patch */
static u32 g_tmp[128];
static u32 g_patch_len;

/* ------------------------------------------------------------------ */
/* flash access (S29GL, 16-bit bus, P2 uncached). While an erase or    */
/* program runs the NOR can't serve code: these run from RAM with      */
/* SR.BL set and touch only the chip, RAM and the RTC.                 */

#ifndef HOSTTEST
#define FLW(off)     (*(volatile u16 *)(0xa0000000UL + (uptr)(off)))
#define SYNCO()      __asm__ volatile (".word 0x00ab" ::: "memory")
static u16 fl_read16(u32 off) { return FLW(off); }
static void fl_cmd(u32 off, u16 v) { FLW(off) = v; SYNCO(); }
static void fl_reset(void) { fl_cmd(0, 0xf0); }
static void fl_unlock(void) { fl_cmd(0xaaa, 0xaa); fl_cmd(0x554, 0x55); }

/* DQ6 toggle polling; 0 = done, -1 = DQ5 (chip timeout), -2 = our timeout */
static int fl_wait(u32 off, u32 max_secs)
{
	u16 a, b;
	u8 last = *RSECCNT;
	u32 secs = 0, spins = 0;
	for (;;) {
		a = FLW(off); b = FLW(off);
		if (((a ^ b) & 0x40) == 0) return 0;
		if (b & 0x20) {
			a = FLW(off); b = FLW(off);
			return ((a ^ b) & 0x40) == 0 ? 0 : -1;
		}
		if (*RSECCNT != last) { last = *RSECCNT; if (++secs > max_secs) return -2; }
		if (++spins > 400000000UL) return -2;   /* RTC not ticking */
	}
}

static int fl_erase_sector(u32 sect)
{
	int r;
	fl_unlock(); fl_cmd(0xaaa, 0x80);
	fl_unlock(); fl_cmd(sect, 0x30);
	r = fl_wait(sect, 30);
	if (r) fl_reset();
	return r;
}

static int fl_program_word(u32 off, u16 v)
{
	int r;
	fl_unlock(); fl_cmd(0xaaa, 0xa0);
	fl_cmd(off, v);
	r = fl_wait(off, 2);
	if (r) fl_reset();
	return r;
}

static u32 sr_block(void)
{
	u32 sr;
	__asm__ volatile ("stc sr,%0" : "=r"(sr));
	__asm__ volatile ("ldc %0,sr" :: "r"(sr | 0x100000f0UL));
	return sr;
}
static void sr_restore(u32 sr) { __asm__ volatile ("ldc %0,sr" :: "r"(sr)); }
#else
static u16 fl_read16(u32 off) { return (u16)(host_nor[off] << 8 | host_nor[off + 1]); }
static void fl_reset(void) { }
static int fl_erase_sector(u32 sect) { return host_erase(sect, SECT_SIZE); }
static int fl_program_word(u32 off, u16 v) { return host_program16(off, v); }
static u32 sr_block(void) { return 0; }
static void sr_restore(u32 sr) { (void)sr; }
#endif

static u16 img16(const u32 *img, u32 i) { return (u16)(((const u8 *)img)[i] << 8 | ((const u8 *)img)[i + 1]); }

/* read the sector through P2 (never through the cache) */
static void read_sector(u32 sect, u32 *dst)
{
	u32 i;
	for (i = 0; i < SECT_SIZE; i += 2) {
		u16 w = fl_read16(sect + i);
		((u8 *)dst)[i] = (u8)(w >> 8);
		((u8 *)dst)[i + 1] = (u8)w;
	}
}

/* first mismatching byte offset, or -1 */
static long compare_sector(u32 sect, const u32 *img)
{
	u32 i;
	for (i = 0; i < SECT_SIZE; i += 2)
		if (fl_read16(sect + i) != img16(img, i)) return (long)i;
	return -1;
}

struct wr_result { int erase, prog; u32 prog_at; long bad; };

/* erase + program + verify one sector from img; runs with SR.BL set */
static void __attribute__((noinline)) write_sector(u32 sect, const u32 *img, struct wr_result *res)
{
	u32 i, sr = sr_block();
	res->erase = fl_erase_sector(sect);
	res->prog = 0; res->prog_at = 0; res->bad = -1;
	if (res->erase == 0) {
		for (i = 0; i < SECT_SIZE; i += 2) {
			u16 v = img16(img, i);
			if (v == 0xffff) continue;
			if (fl_program_word(sect + i, v)) { res->prog = -1; res->prog_at = i; break; }
		}
	}
	fl_reset();
	res->bad = compare_sector(sect, img);
	sr_restore(sr);
}

static void report_wr(const char *what, const struct wr_result *r)
{
	put_s("  "); put_s(what); put_s(": erase "); put_int(r->erase);
	put_s(", program "); put_int(r->prog);
	if (r->prog) { put_s(" at +0x"); put_hex(r->prog_at, 5); }
	put_s(", verify ");
	if (r->bad < 0) put_s("OK"); else { put_s("BAD at +0x"); put_hex((u32)r->bad, 5); }
	endl();
}

/* ------------------------------------------------------------------ */

static u32 crc_buf(u32 crc, const void *p, u32 n) { return crc_update(crc, (const volatile u8 *)p, n); }

/* find the sys0 directory entry for name; 0 if not found exactly once */
static int find_fs_entry(const char *name, u32 *addr, u32 *size)
{
	u32 o, n = 0, len = 0;
	while (name[len]) len++;
	for (o = FS_DIR_START; o < FS_DIR_END; o += 16) {
		const volatile u8 *e = NORP(o);
		if (!mem_eq((const void *)e, name, len) || e[len] != 0) continue;
		if (be16n(o + 16) != 0xffff) continue;
		*addr = (be16n(o + 20) << 16) | be16n(o + 22);
		*size = (be16n(o + 24) << 16) | be16n(o + 26);
		n++;
	}
	return n == 1;
}

/* open a file through the BIOS FAT code (with the A4800 CD-bit workaround) */
static int open_file(const char *name)
{
	int fd = bios_open(name, 0);
	if (fd == -37) {
		if (bios_mount(0) == 0) return -1;
		fd = (short)bios_fat_open(name, 4, 0x80);
	}
	return fd;
}

static void halt(const char *msg)
{
	say_c(RED, msg);
	say_c(RED, "Photograph this screen, then press RESET.");
	put_s("Stopped."); status(RED);
	HANG();
}

/* wait for YAKU/KETTEI held 3 s; returns 0 if confirmed */
static int confirm_write(void)
{
	int held = 0;
	u8 last = *RSECCNT;
	u32 spins = 0;
	for (;;) {
		put_s("HOLD YAKU/KETTEI 3 s TO WRITE FLASH.  RESET = cancel");
		status(RED);
		while (*RSECCNT == last)
			if (++spins > 50000000UL) return -1;   /* RTC not ticking: refuse */
		spins = 0;
		last = *RSECCNT;
		if (KEYSC[3] & (1 << 6)) { if (++held >= 3) return 0; }
		else held = 0;
	}
}

int main(void)
{
	volatile struct dics_r *rh = (volatile struct dics_r *)NORP(0x1ff80);
	u32 bios_crc, addr = 0, size = 0, slot_off, crc, lba, crc_dummy;
	u32 first[128];
	int fd, r, n;
	long start;
	struct wr_result wr;

	crc_init();
	lcd_fill(0, 0, LCD_W, LCD_H, WHITE);
	say_c(BLUE, DRYRUN ? VERSION " - DRY RUN (never writes flash)" : VERSION " - WRITE build");

	/* 1. right unit, right BIOS, right firmware image */
	bios_crc = ~crc_update(0xffffffffUL, NORP(0), 0x1f000);
	put_s("BIOS CRC "); put_hex(bios_crc, 8);
	put_s("  R header: "); put_ascii(rh->sig, 12); put_c(' '); put_ascii(rh->model, 4); endl();
	if (bios_crc != UNIT_BIOS_CRC || !mem_eq((const void *)rh->sig, UNIT_RSIG, 12) ||
	    !mem_eq((const void *)rh->model, UNIT_MODEL, 4))
		halt(UNIT_HALT);

	if (!find_fs_entry(TGT_NAME, &addr, &size))
		halt("sys0 entry for " TGT_NAME " not found. Nothing written.");
	put_s("Target " TGT_NAME " at 0x"); put_hex(addr, 7); put_s(", 0x"); put_hex(size, 5);
	put_s(" bytes, sector 0x"); put_hex(addr & ~(SECT_SIZE - 1), 7); endl();
	if (addr != TGT_ADDR || size != TGT_SIZE || (addr & ~(SECT_SIZE - 1)) != TGT_SECT ||
	    addr + size > TGT_SECT + SECT_SIZE || TGT_SECT < MIN_PATCH_OFF)
		halt("Target is not where v1 expects it. Nothing written.");
	slot_off = addr - TGT_SECT;

	read_sector(TGT_SECT, g_orig);
	crc = crc_buf(0xffffffffUL, g_orig, slot_off);
	crc = ~crc_buf(crc, (const u8 *)g_orig + slot_off + size, SECT_SIZE - slot_off - size);
	put_s("  sector CRC outside slot "); put_hex(crc, 8);
	put_s(crc == TGT_CRC_OUT ? " (matches dump)" : " (DIFFERENT)");
	put_s(", whole "); put_hex(~crc_buf(0xffffffffUL, g_orig, SECT_SIZE), 8); endl();
	if (crc != TGT_CRC_OUT)
		halt("Sector doesn't match the verified dump. Nothing written.");
	put_s("  slot header: "); put_ascii((const char *)g_orig + slot_off, 22); endl();
	if (!mem_eq((const u8 *)g_orig + slot_off, "CASIODICPLUGIN10", 16))
		halt("Slot doesn't start with a plugin header. Nothing written.");

	/* 2. SD: read PATCH.BIN into the new image */
	if (find_bios_routines() != 0)
		halt("BIOS routines not found. Nothing written.");
	bios_sd_fs_init();
	fd = open_file("PATCH.BIN");
	put_s("open PATCH.BIN -> "); put_int(fd); endl();
	if (fd < 0) halt("PATCH.BIN not found. Nothing written.");
	memcpy(g_new, g_orig, SECT_SIZE);
	memset((u8 *)g_new + slot_off, 0xff, size);
	g_patch_len = 0;
	for (;;) {
		n = bios_read(fd, g_tmp, 512);
		if (n <= 0) break;
		if (g_patch_len + (u32)n > size) { bios_close(fd); halt("PATCH.BIN is bigger than the slot. Nothing written."); }
		memcpy((u8 *)g_new + slot_off + g_patch_len, g_tmp, (u32)n);
		g_patch_len += (u32)n;
		if (n < 512) break;
	}
	bios_close(fd);
	{
		const u8 *p = (const u8 *)g_new + slot_off;
		put_s("  PATCH.BIN "); put_dec(g_patch_len); put_s(" bytes, name ");
		put_ascii((const char *)p + 16, 8);
		put_s(", CRC "); put_hex(~crc_buf(0xffffffffUL, p, g_patch_len), 8); endl();
		if (g_patch_len < 0x90 || !mem_eq(p, "CASIODICPLUGIN10", 16) || !mem_eq(p + 0x28, "L000", 4) ||
		    p[0x22] != 0 || p[0x23] != 0 || be32(p + 0x2c) != 0x70000000UL ||
		    be32(p + 0x30) != 0x74000000UL || be32(p + 0x34) > 0x8000UL)
			halt("PATCH.BIN is not a CASIODICPLUGIN10 image. Nothing written.");
	}
	put_s("New sector CRC "); put_hex(~crc_buf(0xffffffffUL, g_new, SECT_SIZE), 8); endl();
	if (mem_eq(g_new, g_orig, SECT_SIZE))
		halt("Flash already holds exactly this. Nothing to do.");

	/* 3. backup of the original sector into PATCHLOG.BIN, read back */
	fd = open_file("PATCHLOG.BIN");
	if (fd < 0) halt("PATCHLOG.BIN not found (tools/make_patchlog.py). Nothing written.");
	r = bios_read(fd, first, 512);
	bios_close(fd);
	if (r != 512 || !mem_eq(first, TAG, 16))
		halt("PATCHLOG.BIN is not a fresh placeholder. Nothing written.");
	memcpy(nonce, first + 4, 8);
	total_sectors = be32(first + 7);
	if (be32(first + 6) != 0 || total_sectors != BACKUP_SECTORS + LOG_SECTORS)
		halt("PATCHLOG.BIN has the wrong size. Nothing written.");
	start = fat_locate();
	if (start < 0) start = find_tag(0, 0);
	if (start < 0) halt("Can't locate PATCHLOG.BIN sectors. Nothing written.");
	lba = (u32)start; crc_dummy = 0xffffffffUL;
	if (write_range(0, BACKUP_SECTORS, &lba, BACKUP_SECTORS, &crc_dummy) != 0)
		halt("Backup to SD failed. Nothing written to flash.");
	put_s("Backup of sector 0x"); put_hex(TGT_SECT, 7); put_s(" saved to PATCHLOG.BIN, CRC "); put_hex(~crc_dummy, 8); endl();

	/* 4. write */
	if (DRYRUN) {
		say_c(GREEN, "DRY RUN OK: all checks passed. Flash NOT touched.");
	} else if (confirm_write() != 0) {
		say_c(RED, "Not confirmed. Flash NOT touched.");
	} else {
		say("Erasing + programming sector (about 5 s)...");
		put_s("Writing flash - do not power off"); status(RED);
		write_sector(TGT_SECT, g_new, &wr);
		report_wr("write", &wr);
		if (wr.bad >= 0) {
			write_sector(TGT_SECT, g_new, &wr);
			report_wr("retry", &wr);
		}
		if (wr.bad >= 0) {
			say_c(RED, "Patch failed: restoring the original sector...");
			write_sector(TGT_SECT, g_orig, &wr);
			report_wr("restore", &wr);
			if (wr.bad >= 0) write_sector(TGT_SECT, g_orig, &wr), report_wr("restore 2", &wr);
			say_c(wr.bad < 0 ? GREEN : RED, wr.bad < 0 ? "Original restored." :
			      "RESTORE FAILED. Don't power off; photograph screen.");
		} else {
			say_c(GREEN, "PATCHED and verified.");
		}
	}

	/* 5. log */
	if (write_range(BACKUP_SECTORS, total_sectors, &lba, BACKUP_SECTORS, &crc_dummy) != 0)
		say_c(RED, "Log write failed (backup is saved).");
	say("Log saved. Photograph the screen, then press RESET.");
	put_s("Finished."); status(GREEN);
	HANG();
	return 0;
}
