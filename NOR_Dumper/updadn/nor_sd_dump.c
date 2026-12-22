/*
 * NOR SD Dump v2.4: Test Menu "OS UPDATE" payload (UPDADN2.BIN) that copies
 * the whole NOR flash of a Casio EX-word XD-A4800 (CY104) to the SD card.
 *
 * How it writes without a file system driver of its own:
 *
 *   - On the PC you put a placeholder file NORDUMP.BIN on the card
 *     (tools/make_placeholder.py). Every 512-byte sector of it starts with a
 *     tag: "EXWNORDUMP-SLOT1", an 8-byte random nonce, the sector index and
 *     the sector count.
 *   - The payload uses the BIOS's own SD and FAT routines (addresses from
 *     the CY102 BIOS, which is byte-identical to the A4800 BIOS: CRC32 of
 *     0-0x1F000 is B4E2DDED) to open NORDUMP.BIN and read its first sector,
 *     which gives it the nonce.
 *   - It then reads raw SD sectors to find the tagged sectors and overwrites
 *     ONLY sectors whose tag matches (right nonce, right index). Each chunk is
 *     read back and compared after writing.
 *
 * The NOR flash is only ever read. Nothing outside NORDUMP.BIN's own sectors
 * is written on the SD card, and the FAT is never touched (the file keeps its
 * size, only its contents change). If the BIOS CRC doesn't match, or the
 * placeholder isn't there, nothing is written at all.
 *
 * Layout of NORDUMP.BIN after a successful run:
 *   sectors 0 .. N-1   : NOR image (N = flash size from the R header / 512)
 *   sectors N .. end   : text log (NUL padded)
 * tools/split_dump.py splits it into <model>_NOR.BIN and NORLOG.TXT.
 */
#include "font8x12.h"
#ifdef HOSTTEST
#include "host_shim.h"
#endif

#define VERSION   "NOR SD Dump v3.1 (UPDADN)"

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
#define COUNTDOWN       15               /* seconds before it starts on its own */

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

static const struct { u32 crc; const char *what; } known_bios[] = {
	{ 0xB4E2DDEDUL, "DP5 BIOS 2009/12/21 (CY102/104/113/126)" },
	{ 0x26557F51UL, "DP6 BIOS 2010/12/01 (CY167 XD-B9800)" },
	{ 0x200B89E0UL, "DP6 BIOS 2010/12/01 (CY197 E-B800)" },
	{ 0x96D4A4E4UL, "XD-D BIOS 2011/11/15 (CY405 XD-D10000)" },
	{ 0x0603CC81UL, "XD-D BIOS 2011/11/17 (CY413 XD-D7300)" },
};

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
			put_s("Searching for NORDUMP.BIN sectors... "); put_dec(lba >> 11);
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
/* locate NORDUMP.BIN by reading the FAT structures ourselves (raw reads) */

static u32 le16(const u8 *p) { return p[0] | ((u32)p[1] << 8); }
static u32 le32(const u8 *p) { return le16(p) | (le16(p + 2) << 16); }

static int dir_find(const u8 *sec, u32 *clus)
{
	int e;
	for (e = 0; e < 16; e++) {
		const u8 *d = sec + e * 32;
		if (d[0] == 0) return -1;                       /* end of directory */
		if (d[0] == 0xe5 || d[11] == 0x0f || (d[11] & 0x18)) continue;
		if (mem_eq(d, "NORDUMP BIN", 11)) {
			*clus = (le16(d + 20) << 16) | le16(d + 26);
			return 1;
		}
	}
	return 0;
}

/* returns the SD sector of NORDUMP.BIN's first cluster if its tag checks out, else -1 */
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
	if (found != 1 || clus < 2) { say("  FAT: NORDUMP.BIN not in the root directory"); return -1; }
	c = data + (clus - 2) * spc;
	put_s("  FAT: NORDUMP.BIN cluster "); put_dec(clus); put_s(" = sector "); put_dec(c);
	if (sd_read(c, 1, b) == 0 && tag_ok(checkbuf, 0)) {
		put_s(" (tag OK)"); endl();
		return (long)c;
	}
	put_s(" (tag NOT found: "); put_ascii((const char *)b, 16); put_c(')'); endl();
	return -1;
}

/* fill databuf with the contents for file sectors idx .. idx+n-1 */
static void fill_data(u32 idx, u32 n, u32 nor_sectors)
{
	u32 k;
	for (k = 0; k < n; k++) {
		u32 s = idx + k;
		u32 *d = databuf + k * 128;
		if (s < nor_sectors) {
			copy_words(d, (const volatile u32 *)NORP(s * 512), 128);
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

static void halt(const char *msg)
{
	say_c(RED, msg);
	say_c(RED, "Photograph this screen, then press RESET.");
	put_s("Stopped."); status(RED);
	HANG();
}

/* wait COUNTDOWN seconds, or until ENTER (訳/決定) is held for ~2 s */
static void countdown(void)
{
	int left = COUNTDOWN, held = 0;
	u8 last = *RSECCNT;
	u32 spins = 0;
	for (;;) {
		put_s("Starting in "); put_dec(left);
		put_s(" s (hold YAKU/KETTEI to start now, RESET to cancel)");
		status(RED);
		while (*RSECCNT == last) {
			if (++spins > 20000000UL) return;      /* RTC not ticking */
		}
		spins = 0;
		last = *RSECCNT;
		if (KEYSC[3] & (1 << 6)) { if (++held >= 2) return; }
		else held = 0;
		if (--left <= 0) return;
	}
}

int main(void)
{
	volatile struct dics_r *rh = (volatile struct dics_r *)NORP(0x1ff80);
	u32 flash, bios_crc, nor_sectors, lba, crc, nor_crc;
	u32 first[128];
	char model[5];
	int fd, r, i;
	long start;

	crc_init();
	lcd_fill(0, 0, LCD_W, LCD_H, WHITE);
	say_c(BLUE, VERSION " - NOR is read only");
	put_s("Loader r4=0x"); put_hex(upd_regs[0], 8); put_s(" r5=0x"); put_hex(upd_regs[1], 8);
	put_s(" SR=0x"); put_hex(upd_regs[2], 8); endl();
#ifndef HOSTTEST
	/* which header spelling the loader accepted (v3.1: header-variant cards) */
	put_s("Header: "); put_ascii((const char *)0x8c18ff80UL, 40); endl();
#endif

	/* 1. which BIOS? find the routines we need in it */
	bios_crc = ~crc_update(0xffffffffUL, NORP(0), 0x1f000);
	put_s("BIOS CRC32 0-1F000: "); put_hex(bios_crc, 8); endl();
	for (i = 0; i < (int)(sizeof(known_bios) / sizeof(known_bios[0])); i++)
		if (known_bios[i].crc == bios_crc) break;
	if (i < (int)(sizeof(known_bios) / sizeof(known_bios[0]))) {
		put_s("  known: "); put_s(known_bios[i].what); endl();
	} else {
		say("  not a BIOS we have a reference image for; searching by signature");
	}
	say("Locating BIOS routines:");
	if (find_bios_routines() != 0)
		halt("Some BIOS routines weren't found uniquely. Nothing written.");
	say_c(GREEN, "  all routines found");

	/* 2. R header -> flash size and model */
	put_s("R header: "); put_ascii(rh->sig, 12); put_c(' '); put_ascii(rh->model, 4);
	flash = be32((const void *)&rh->flash_size);
	put_s(" size 0x"); put_hex(flash, 8); endl();
	if (!mem_eq((const void *)rh->sig, "CASIODICS", 9) || rh->sig[11] != 'R' ||
	    be32((const void *)&rh->magic) != 0x55aaaa55UL || flash < 0x100000UL ||
	    flash > 0x04000000UL)
		halt("R header not valid. Nothing written.");
	for (i = 0; i < 4; i++) model[i] = rh->model[i];
	model[4] = 0;
	nor_sectors = flash / 512;

	/* 3. BIOS SD + FAT init, open the placeholder through the BIOS FAT code */
	say("Initialising SD card with the BIOS driver...");
	bios_sd_fs_init();
	put_s("  powered="); put_dec(BIOS_SD_POWERED); put_s(" SD_INFO1=0x");
	put_hex(SD_INFO1, 4); endl();
	/*
	 * v2.4/v2.5 failed here with -37. The BIOS open (0x8000c3f0) first calls
	 * 0x8000ca30, which wants the CD bit (SD_INFO1 bit 5). On the A4800 it
	 * never sets: SD_INFO1 stays 0x0780, and bit 10 (DAT3 card detect) says
	 * the card is there. So if the normal open gives -37, do what c3f0 does
	 * after that check: mount (0x8000b114(0), returns 1 on success), then
	 * the FAT open 0x8000999c(path, 4, 0x80).
	 */
	fd = bios_open("NORDUMP.BIN", 0);
	put_s("  BIOS open -> "); put_int(fd); put_s("  SD_INFO1=0x"); put_hex(SD_INFO1, 4);
	put_s((SD_INFO1 & 0x400) ? " (DAT3: card present)" : " (DAT3: no card)"); endl();
	if (fd == -37) {
		r = bios_mount(0);
		put_s("  CD bit clear: mounting directly -> "); put_int(r);
		put_s("  card type "); put_dec(BIOS_SD_TYPE); endl();
		if (r == 0)
			halt("Mount failed (card unreadable or not FAT). Nothing written.");
		fd = (short)bios_fat_open("NORDUMP.BIN", 4, 0x80);
	}
	put_s("  open NORDUMP.BIN -> "); put_int(fd); put_s("  card type ");
	put_dec(BIOS_SD_TYPE); put_s(BIOS_SD_TYPE == 2 ? " (SDHC)" : " (SD)"); endl();
	if (fd < 0)
		halt("NORDUMP.BIN not found (run tools/make_placeholder.py). Nothing written.");
	r = bios_read(fd, first, 512);
	bios_close(fd);
	put_s("  read first sector -> "); put_int(r); endl();
	if (r != 512 || !mem_eq(first, TAG, 16))
		halt("NORDUMP.BIN is not a placeholder (or was already used). Nothing written.");
	memcpy(nonce, first + 4, 8);
	total_sectors = be32(first + 7);
	put_s("  placeholder: "); put_dec(total_sectors); put_s(" sectors, nonce ");
	for (i = 0; i < 8; i++) put_hex(nonce[i], 2);
	endl();
	if (be32(first + 6) != 0 || total_sectors <= LOG_SECTORS)
		halt("Placeholder header is odd. Nothing written.");
	if (total_sectors - LOG_SECTORS < nor_sectors) {
		put_s("  placeholder too small: dumping only the first ");
		put_dec((total_sectors - LOG_SECTORS) >> 11); put_s(" MB"); endl();
		nor_sectors = total_sectors - LOG_SECTORS;
	}

	/* 4. find the file's first sector on the card (read only) */
	start = fat_locate();
	if (start < 0) {
		say("  falling back to a raw search of the card");
		start = find_tag(0, 0);
	}
	if (start < 0)
		halt("Could not locate NORDUMP.BIN's sectors. Nothing written.");
	put_s("  NORDUMP.BIN starts at SD sector "); put_dec((u32)start); endl();

	put_s("Will write "); put_dec(nor_sectors >> 11); put_s(" MB of NOR (");
	put_s(model); put_s(") + log into NORDUMP.BIN only."); endl();
	countdown();

	/* 5. dump */
	lba = (u32)start;
	crc = 0xffffffffUL;
	say("Writing NOR image...");
	r = write_range(0, nor_sectors, &lba, nor_sectors, &crc);
	if (r != 0)
		halt("Dump stopped. Card may hold a partial image; re-run make_placeholder.py.");
	crc = ~crc;
	nor_crc = ~crc_update(0xffffffffUL, NORP(0), nor_sectors * 512);
	put_s("CRC32 written: "); put_hex(crc, 8); put_s("  NOR re-read: "); put_hex(nor_crc, 8);
	endl();
	if (crc != nor_crc)
		say_c(RED, "  CRCs differ: NOR reads are not stable!");
	put_s("Model "); put_s(model); put_s(", "); put_dec(nor_sectors * 512); put_s(" bytes"); endl();

	/* 6. log */
	say("Writing log...");
	r = write_range(nor_sectors, total_sectors, &lba, nor_sectors, &crc);
	if (r != 0)
		halt("Log write failed (the NOR image itself is complete).");

	say_c(GREEN, "DONE. NOR image + log are in NORDUMP.BIN on the SD card.");
	say_c(GREEN, "Note the CRC32 above, then press RESET and copy the card.");
	put_s("Finished. CRC32 "); put_hex(crc, 8); status(GREEN);
	HANG();
	return 0;
}
