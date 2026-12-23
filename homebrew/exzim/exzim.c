/*
 * EXZIM - Z-machine (Infocom) version 3 interpreter for the EX-word Homebrew Launcher.
 * An ordinary SDBOOT program: EXZIM.BIN goes in \HOMEBREW\ on the card, story files (*.Z3) in \GAMES\.
 * Written from the Z-Machine Standards Document; no code from other interpreters.
 *
 * Program and data share the 30 KB plugin window (0x74000800-0x74007FFF). The story's dynamic memory is kept in
 * RAM; everything else is read from the card through a small page cache that gets whatever RAM is left.
 *
 * Keyboard: read from the shared key map that KEYMAP.BIN makes (../keymap/keymap.h); without one EXZIM asks you to run
 * KEYMAP and leaves. On models with the small touch panel (XD-N4800; XD-B and XD-D not tried) it shows the status line and what you are carrying; see "small panel". SAVE writes \\crd0\GAMES\<story>.SAV. Nothing else is ever written.
 */
#ifdef HOST
#include "tests/host.h"
#define exzim_main entry
#else
#include "lcd.h"
/* The entry point only jumps to exzim_main(): with all the C code in one section the linker can shorten the calls (-mrelax) */
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n"
        ".section .text.entry,\"ax\"\n.align 2\n.global _entry\n_entry:\tmov.l 1f,r0\n\tjmp @r0\n\tnop\n\t.align 2\n1:\t.long _exzim_main\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int); int sys_get_filesize(int);
int sys_seek(int, int, int); int sys_create(const char *, int); int sys_delete(const char *);
int sys_write(int, const void *, int);
int sys_findfirst(const char *, int *, char *, u32 *); int sys_findnext(int, char *, u32 *); int sys_findclose(int);
extern char heap[];
#define HEAP_END ((char *)0x74008000)
#define POLL_DELAY(n) do { u32 d_; for (d_ = 0; d_ < (n); d_++) __asm__ volatile ("nop"); } while (0)
#endif
#include "../keymap/keymap.h"
#include "../sdload/oswake.h"
#define SS_CW 7                /* 34 characters a line: room names can be long */
#include "../sdload/subscr.h"

typedef signed short s16;
#define COLS   65
#define P_COLS 34              /* characters a line on the small panel */
#define ROWS   26              /* row 0 = status line, 1..25 = text */
#define PGSH   8               /* small pages: far fewer card reads when a big story leaves room for only a few */
#define PGSZ   (1 << PGSH)
#define MAXPG  32
#define MINPG  3
#define STKW   640             /* Z-machine stack, words (Zork I-III peak is far below this, see README) */
#define WORDMAX 64
#define DIR    "\\\\crd0\\GAMES\\"
#define MAXGAMES 200           /* story list: 16 bytes each, in the memory a running game would use */
#define LISTROWS 14            /* list lines on screen; with the title and help this stays below the [MORE] limit */

typedef struct {
	/* small fields first: SH-4 reaches the first 60 bytes with short instructions */
	u32 pc;
	int sp, fp;                /* fp = index of the first local of the current routine */
	int dynsize, n;            /* n = operand count */
	u8 *dyn, *lastp, *pages; u32 lastno;
	int globals, objs, halt, wlen, col, win;
	u32 dirty;
	int lines;                 /* lines printed since the last key wait */
	int fd, npg, dict, abbr;
	u32 fsize, tick, rnd;
	int a[4];                  /* operands */
	u16 ign[6], prev[6]; int pen;  /* pen > 0: the touch pad is (or just was) touched */
	u8 keymap[KM_SIZE];        /* see keymap.h */
	u8 panel; subscr ss;       /* panel = 1: the small panel is ours */
	u8 me, moved;              /* the player's object (0 = not known) and the first one moved since the last prompt */
	char *cap, *capend;        /* cap set: outc() writes there instead of on the screen */
	char name[16];             /* story file name */
	char word[WORDMAX];
	char last[COLS];           /* last command, for Up */
	u16 pgno[MAXPG], pgage[MAXPG];
	char scr[ROWS][COLS];      /* the text on screen; only drawn when the program waits for a key */
	u16 stk[STKW];
#ifdef HOST
	u32 misses, instrs; int spmax;
#endif
} zstate;
#ifdef HOST
#define Z (*(zstate *)heap)
#else
register zstate *zp __asm__("r13");    /* set in entry(), which also gives the OS its r13 back */
#define Z (*zp)
#endif

/* ---------- helpers (no libc) ---------- */
void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, __SIZE_TYPE__ n) { char *a = d; while (n--) *a++ = (char)c; return d; }
static char *scpy(char *d, const char *s) { while ((*d = *s++)) d++; return d; }
/* the sh-elf libgcc has no divide helper for -m4a-nofpu */
static u32 udivmod(u32 a, u32 b, u32 *rem)
{
	u32 q = 0, r = 0; int i;
	for (i = 31; i >= 0; i--) { r = (r << 1) | ((a >> i) & 1); q <<= 1; if (r >= b) { r -= b; q |= 1; } }
	*rem = r; return q;
}

/* ---------- screen ---------- */
static void draw_row(int row, const char *t, u16 fg, u16 bg)
{
	int c, r, b;
	win(4, (u16)(4 + row * 12), COLS * 8, 12);
	for (r = 0; r < 12; r++)
		for (c = 0; c < COLS; c++) {
			u8 ch = (u8)t[c], bits = font8x12[((ch < 0x20 || ch > 0x7e) ? 0 : ch - 0x20) * 12 + r];
			for (b = 7; b >= 0; b--) lw((bits >> b) & 1 ? fg : bg);
		}
}
static void render(void)
{
	int r;
	for (r = 0; r < ROWS; r++)
		if ((Z.dirty >> r) & 1) draw_row(r, Z.scr[r], C_FG, r ? C_BG : C_SEL);
	Z.dirty = 0;
}
static void cls(void)
{
	memset(Z.scr, ' ', sizeof Z.scr);
	Z.dirty = (1u << ROWS) - 1; Z.col = 0; Z.lines = 0; Z.wlen = 0;
}
static int get_key(void);
static void scroll(void)
{
	memcpy(Z.scr[1], Z.scr[2], (ROWS - 2) * COLS);
	memset(Z.scr[ROWS - 1], ' ', COLS);
	Z.dirty |= (1u << ROWS) - 2;
	Z.col = 0;
	if (++Z.lines >= ROWS - 2) {
		memcpy(Z.scr[ROWS - 1], "[MORE]", 6);
		get_key();
		memset(Z.scr[ROWS - 1], ' ', COLS);
		Z.dirty |= 1u << (ROWS - 1);
		Z.lines = 0;
	}
}
static void flush_word(void)
{
	int i;
	if (Z.wlen && Z.col + Z.wlen > COLS) scroll();
	for (i = 0; i < Z.wlen; i++) Z.scr[ROWS - 1][Z.col++] = Z.word[i];
	if (Z.wlen) Z.dirty |= 1u << (ROWS - 1);
	Z.wlen = 0;
}
static void outc(int c)
{
	if (Z.cap) { if (Z.cap < Z.capend) *Z.cap++ = (char)c; return; }
#ifdef HOST
	if (!host_quiet) putchar(c == 13 ? 10 : c);
#endif
	if (Z.win) return;                 /* upper window (split screen) isn't supported: drop its text */
	if (c == 13 || c == 10) { flush_word(); scroll(); return; }
	if (c < 32 || c > 126) { if (!c) return; c = '?'; }
	if (c == ' ') { flush_word(); if (Z.col < COLS) Z.col++; return; }
	if (Z.wlen == WORDMAX) flush_word();
	Z.word[Z.wlen++] = (char)c;
}
static void outs(const char *s) { while (*s) outc(*s++); }
static char *numstr(char *e, int v)    /* writes backwards from e, returns the start */
{
	u32 u = v < 0 ? (u32)-v : (u32)v, r;
	*--e = 0;
	do { u = udivmod(u, 10, &r); *--e = (char)('0' + r); } while (u);
	if (v < 0) *--e = '-';
	return e;
}
static void outn(int v) { char b[12]; outs(numstr(b + 12, v)); }
static void fatal(const char *s) { if (!Z.halt) { Z.halt = 1; outs("\n** "); outs(s); outs(" **\n"); } }

/* ---------- small panel (what ../sdload/subscr.h supports; Z.panel stays 0 on other models): two status lines, then the inventory ---------- */
#define P_TOP 29
static void p_draw(const char *room, const char *score, char *inv)      /* cuts inv up unless it is empty */
{
	int y, n, i;
	ss_fill(0, 0, SS_W, P_TOP - 1, C_SEL);
	ss_text(1, 2, room, C_FG, C_SEL); ss_text(SS_W - 24 * SS_CW - 1, 15, score, C_FG, C_SEL);
	ss_fill(0, P_TOP - 1, SS_W, SS_H - P_TOP + 1, C_BG);
	for (y = P_TOP + 2; *inv; y += 13) {
		for (n = i = 0; inv[i] && i < P_COLS; i++) if (inv[i] == ' ') n = i;
		if (!inv[i] || !n) n = i;
		else if (y > SS_H - 26) { scpy(inv + (n > P_COLS - 3 ? P_COLS - 3 : n), "..."); n = P_COLS; }      /* the last line, and there is more */
		i = inv[n]; inv[n] = 0;
		ss_text(1, y, inv, C_FG, C_BG);
		if (!i || y > SS_H - 26) break;
		inv += n + (i == ' '); if (i != ' ') *inv = (char)i;
	}
}

/* ---------- keys ---------- */
/* bits already set when we start are ignored until they read 0 once */
static void keys_start(void) { int w; POLL_DELAY(0x100000); for (w = 0; w < 6; w++) { Z.ign[w] = KEYSC[w]; Z.prev[w] = 0; } }
static void keys_sync(void) { int w; for (w = 0; w < 6; w++) { u16 v = KEYSC[w]; Z.ign[w] &= v; Z.prev[w] = v & ~Z.ign[w]; } Z.pen = 4; }
static int pad(void) { return Z.keymap[K_SPACE] == KM_TOUCH && os_touch(); }      /* the touch pad, if it is the space bar */
/* waits for a fresh press of any key, returns word * 16 + bit. Keeps the screen bright for the first 5 minutes. */
static int raw_key(void)
{
	int w, b, t = 0; u8 last = *RSEC;
	for (;;) {
		if (*RSEC != last) { last = *RSEC; if (!(++t & 15) && t <= 300) os_wake(); }
		if (pad()) { w = Z.pen; Z.pen = 4; if (!w) { os_wake(); return KM_TOUCH; } }
		else if (Z.pen) Z.pen--;                          /* 4 "up" readings in a row before a new tap counts */
		Z.rnd = Z.rnd * 1103515245u + 12345u + *RSEC;     /* the time you take to type seeds RANDOM */
		for (w = 0; w < 6; w++) {
			u16 v = KEYSC[w], fresh;
			Z.ign[w] &= v; v &= ~Z.ign[w];
			fresh = v & ~Z.prev[w];
			Z.prev[w] = (Z.prev[w] & v) | (fresh & -fresh);   /* two at once: report one now, one next time */
			if (!fresh) continue;
			for (b = 0; !((fresh >> b) & 1); b++) ;
			POLL_DELAY(0x20000);                              /* contact bounce */
			os_wake();
			return w * 16 + b;
		}
	}
}
static int get_key(void)               /* draws pending text, waits; returns a K_ code or -1 for an unmapped key */
{
	render(); os_wake(); keys_sync();
	return keymap_fold(keymap_find(Z.keymap, raw_key()));
}

static int write_file(const char *path, const void *const *p, const int *n, int cnt)
{
	int fd, i, ok = 1;
	sys_delete(path);
	if (sys_create(path, 1) < 0) return 0;
	fd = sys_open(path, 2);
	if (fd < 0) return 0;
	for (i = 0; i < cnt; i++) if (sys_write(fd, p[i], n[i]) != n[i]) { ok = 0; break; }
	sys_close(fd);
	return ok;
}
static int load_keys(void) { return keymap_load(KM_FILE, Z.keymap); }     /* the map KEYMAP saved */

/* ---------- story memory ---------- */
static int read_at(u32 off, u8 *d, int n)
{
	return sys_seek(Z.fd, (int)off, 0) >= 0 && sys_read(Z.fd, d, n) == n;
}
static u8 *page(u32 no)
{
	int i, old = 0;
	Z.tick++;
	for (i = 0; i < Z.npg; i++)
		if (Z.pgno[i] == no) goto hit;
	for (i = 1; i < Z.npg; i++) if (Z.pgage[i] < Z.pgage[old]) old = i;
	i = old;
	{
		u32 off = no << PGSH, n = PGSZ;
		if (off >= Z.fsize) { memset(Z.pages + (i << PGSH), 0xff, PGSZ); Z.pgno[i] = (u16)no; goto hit; }   /* same Zork III bug: 0xffff ends its bogus string */
		if (off + n > Z.fsize) n = Z.fsize - off;
#ifdef HOST
		Z.misses++;
#endif
		Z.pgno[i] = 0xffff;
		if (!read_at(off, Z.pages + (i << PGSH), (int)n)) { fatal("Can't read the story file"); goto hit; }
		Z.pgno[i] = (u16)no;
	}
hit:
	Z.pgage[i] = (u16)Z.tick;      /* wraps now and then: costs a few extra card reads, nothing else */
	Z.lastno = no;
	return Z.lastp = Z.pages + (i << PGSH);
}
static int rb(u32 a)
{
	if (a < (u32)Z.dynsize) return Z.dyn[a];
	return ((a >> PGSH) == Z.lastno ? Z.lastp : page(a >> PGSH))[a & (PGSZ - 1)];
}
static int rw(u32 a) { int h = rb(a); return h << 8 | rb(a + 1); }
static void wb(u32 a, int v)
{
	a &= 0xffff;
	if (a < (u32)Z.dynsize) Z.dyn[a] = (u8)v;   /* else ignore it: TAKE AIR in Zork III has a bug that does this */
}
static void ww(u32 a, int v) { wb(a, v >> 8); wb(a + 1, v); }

/* ---------- variables and stack ---------- */
static void push(int v)
{
	if (Z.sp >= STKW) { fatal("Stack overflow"); return; }
	Z.stk[Z.sp++] = (u16)v;
#ifdef HOST
	if (Z.sp > Z.spmax) Z.spmax = Z.sp;
#endif
}
static int pop(void) { if (Z.sp <= 0) { fatal("Stack underflow"); return 0; } return Z.stk[--Z.sp]; }
static int getv(int v)
{
	if (!v) return pop();
	if (v < 16) return Z.stk[Z.fp + v - 1];
	return rw(Z.globals + (v - 16) * 2);
}
static void setv(int v, int x)
{
	if (!v) push(x);
	else if (v < 16) Z.stk[Z.fp + v - 1] = (u16)x;
	else ww(Z.globals + (v - 16) * 2, x);
}
/* indirect references (inc, dec, store, load, pull...) use the top of the stack in place */
static int getvi(int v) { if (v) return getv(v); v = pop(); push(v); return v; }
static void setvi(int v, int x) { if (!v) pop(); setv(v, x); }
static int fetch(void) { return rb(Z.pc++); }
static void store(int x) { setv(fetch(), x & 0xffff); }

/* frame below the locals: return pc high, pc low, old fp, store variable */
static void ret(int v)
{
	int sv;
	if (Z.fp < 4) { fatal("Return outside a routine"); return; }
	Z.sp = Z.fp;
	sv = pop(); Z.fp = pop(); Z.pc = (u32)pop(); Z.pc |= (u32)pop() << 16;
	setv(sv, v);
}
static void branch(int cond)
{
	int b = fetch(), off = b & 63;
	if (!(b & 64)) { off = off << 8 | fetch(); if (off & 0x2000) off -= 0x4000; }
	if (!cond == !(b & 128)) {
		if (off == 0 || off == 1) ret(off);
		else Z.pc += (u32)(off - 2);
	}
}
static void call(void)
{
	int sv = fetch(), i, nl; u32 r = (u32)Z.a[0] * 2;
	if (!r) { setv(sv, 0); return; }
	push((int)(Z.pc >> 16)); push((int)(Z.pc & 0xffff)); push(Z.fp); push(sv);
	Z.fp = Z.sp; Z.pc = r;
	nl = fetch();
	if (nl > 15) { fatal("Bad routine"); return; }
	for (i = 0; i < nl; i++) { int d = fetch(); d = d << 8 | fetch(); push(i + 1 < Z.n ? Z.a[i + 1] : d); }
}

/* ---------- text ---------- */
static const char a2[] = "0123456789.,!?_#'\"/\\-:()";
static u32 zstr(u32 a, int depth)      /* prints the string at a, returns the address after it */
{
	int alpha = 0, ab = 0, esc = 0, code = 0, w, s, c;
	do {
		w = rw(a); a += 2;
		for (s = 10; s >= 0; s -= 5) {
			c = (w >> s) & 31;
			if (ab) { if (!depth) zstr((u32)rw(Z.abbr + ((ab - 1) * 32 + c) * 2) * 2, 1); ab = 0; continue; }
			if (esc) { code = code << 5 | c; if (++esc == 3) { outc(code & 0xff); esc = 0; } continue; }
			if (c > 5) {
				if (alpha == 0) outc('a' + c - 6);
				else if (alpha == 1) outc('A' + c - 6);
				else if (c == 6) { esc = 1; code = 0; }
				else if (c == 7) outc(13);
				else outc(a2[c - 8]);
				alpha = 0;
			}
			else if (c == 0) { outc(' '); alpha = 0; }
			else if (c < 4) { ab = c; alpha = 0; }
			else alpha = c - 3;
		}
	} while (!(w & 0x8000) && !Z.halt);
	return a;
}

/* ---------- objects (version 3: 31 property defaults, 9-byte entries) ---------- */
enum { PARENT = 4, SIBLING, CHILD };
static u32 obj(int o) { if (!o) fatal("Object 0 used"); return (u32)Z.objs + 62u + (u32)(o - 1) * 9; }
static int rel(int o, int f) { return o ? rb(obj(o) + (u32)f) : 0; }
static void setrel(int o, int f, int v) { wb(obj(o) + (u32)f, v); }
static void take_out(int o)
{
	int p = rel(o, PARENT), c;
	if (!p) return;
	c = rel(p, CHILD);
	if (c == o) setrel(p, CHILD, rel(o, SIBLING));
	else {
		while (c && rel(c, SIBLING) != o) c = rel(c, SIBLING);
		if (c) setrel(c, SIBLING, rel(o, SIBLING));
	}
	setrel(o, PARENT, 0); setrel(o, SIBLING, 0);
}
static void print_obj(int o) { if (o) zstr((u32)rw(obj(o) + 7) + 1, 0); }
/* address of the size byte of property p, or of the first property lower than p */
static u32 prop(int o, int p)
{
	u32 a = (u32)rw(obj(o) + 7); int s;
	a += 1 + (u32)rb(a) * 2;
	while ((s = rb(a)) && (s & 31) > p && !Z.halt) a += (u32)(s >> 5) + 2;
	return a;
}

/* ---------- status line, input ---------- */
/* the object holding x (or x itself) that is directly in the current room, or 0 */
static int in_room(int x)
{
	int n, p, here = getv(16);
	for (n = 0; x && n < 16; n++) { p = rel(x, PARENT); if (p && p == here) return x; x = p; }
	return 0;
}
/* Version 3 has no fixed place for "the player". But games start by putting the player in the first room, and going somewhere
 * moves the player first, so take the first object moved. If we ever got it wrong, that object gets left behind and we look again. */
static void find_me(void)
{
	int t;
	if (!in_room(Z.me) && (t = in_room(Z.moved))) Z.me = (u8)t;
	Z.moved = 0;
}
static void inventory(void)
{
	char b[P_COLS * 5 + 8]; int o = rel(Z.me, CHILD);
	Z.cap = b; Z.capend = b + sizeof b - 1;
	if (Z.me) outs(o ? "Carrying: " : "Carrying nothing");
	while (o) { print_obj(o); o = rel(o, SIBLING); if (o) outs(", "); }
	*Z.cap = 0; Z.cap = 0;
	p_draw(Z.scr[0] + 1, Z.scr[0] + COLS - 24, b);
}
static void status(void)
{
	char *row = Z.scr[0]; int x = (s16)getv(17), y = getv(18);
	memset(row, ' ', COLS);
	Z.capend = row + COLS; Z.cap = row + 1;
	print_obj(getv(16));
	if (rb(1) & 2) {                    /* time game */
		int pm = x >= 12; if (x > 12) x -= 12; if (!x) x = 12;
		Z.cap = row + COLS - 10; outn(x); outc(':'); if (y < 10) outc('0'); outn(y); outs(pm ? " pm" : " am");
	} else {
		Z.cap = row + COLS - 24; outs("Score: "); outn(x);
		Z.cap = row + COLS - 13; outs("Moves: "); outn(y);
	}
	Z.cap = 0; Z.dirty |= 1;
	find_me();
	if (Z.panel) inventory();
}
/* Shift + letter A-Z, as printed on the keys where there is a label: Q-P = 1-0, A = . and K = ? */
static const char syms[] = ".;/$3%&,8\"?'):9014(57+2*6!";
/* edits one line on the bottom row, returns its length (text in Z.last) */
static int read_line(int max)
{
	char *row = Z.scr[ROWS - 1], b[COLS]; int n = 0, k, i, start, shift = 0;
	flush_word();
	if (Z.col > COLS - 10) scroll();
	start = Z.col;
	if (max > COLS - 1 - start) max = COLS - 1 - start;
	for (;;) {
		memset(row + start, ' ', (__SIZE_TYPE__)(COLS - start));
		memcpy(row + start, b, (__SIZE_TYPE__)n);
		row[start + n] = shift ? '^' : '_';
		Z.dirty |= 1u << (ROWS - 1);
		k = get_key();
		if (k == K_SHIFT) { shift ^= 1; continue; }  /* press and release, then the key (or hold it, both work) */
		if (k == K_ENTER) break;
		if (k == K_DEL) { if (n) n--; }
		else if (k == K_DOWN) n = 0;
		else if (k == K_UP) for (n = 0; n < max && Z.last[n]; n++) b[n] = Z.last[n];
		else if (k >= 0 && k <= K_SPACE && n < max) b[n++] = k == K_SPACE ? (shift ? '-' : ' ') : shift ? syms[k] : (char)('a' + k);
		shift = 0;
	}
	row[start + n] = ' ';
	for (i = 0; i < n; i++) Z.last[i] = b[i];
	Z.last[n] = 0;
	Z.lines = 0;
	scroll();
	return n;
}
__attribute__((noinline)) static int lookup(const char *s, int n) /* dictionary address of the word, or 0 */
{
	u8 z[12]; int i = 0, k = 0, lo, hi, el; u32 key, d = Z.dict;
	while (k < 6) {
		int c = i < n ? (u8)s[i] : 0; const char *p;
		i++;
		if (!c) z[k++] = 5;
		else if (c >= 'a' && c <= 'z') z[k++] = (u8)(c - 'a' + 6);
		else {
			z[k++] = 5;
			for (p = a2; *p && *p != c; p++) ;
			if (*p) z[k++] = (u8)(p - a2 + 8);
			else { z[k++] = 6; z[k++] = (u8)(c >> 5); z[k++] = c & 31; }
		}
	}
	key = (u32)(z[0] << 10 | z[1] << 5 | z[2]) << 16 | (u32)(z[3] << 10 | z[4] << 5 | z[5]) | 0x8000;
	d += (u32)rb(d) + 1;
	el = rb(d); lo = 0; hi = rw(d + 1) - 1; d += 3;
	while (lo <= hi) {
		int m = (lo + hi) >> 1; u32 a = d + (u32)(m * el), v = (u32)rw(a) << 16 | (u32)rw(a + 2);
		if (v == key) return (int)a;
		if (v < key) lo = m + 1; else hi = m - 1;
	}
	return 0;
}
static int is_sep(int c) { int i, n = rb(Z.dict); for (i = 1; i <= n; i++) if (rb(Z.dict + (u32)i) == c) return 1; return 0; }
static void sread(void)
{
	u32 t = Z.a[0], p = Z.a[1]; int n, i, cnt = 0, maxw, max = rb(t) - 1; 
	status();
	n = read_line(max);
	for (i = 0; i < n; i++) wb(t + 1 + (u32)i, Z.last[i]);
	wb(t + 1 + (u32)n, 0);
	maxw = rb(p);
	for (i = 0; i < n && cnt < maxw; ) {
		int st = i;
		if (Z.last[i] == ' ') { i++; continue; }
		if (is_sep(Z.last[i])) i++;
		else while (i < n && Z.last[i] != ' ' && !is_sep(Z.last[i])) i++;
		ww(p + 2 + (u32)cnt * 4, lookup(Z.last + st, i - st));
		wb(p + 4 + (u32)cnt * 4, i - st);
		wb(p + 5 + (u32)cnt * 4, st + 1);
		cnt++;
	}
	wb(p + 1, cnt);
}

/* ---------- save, restore, restart ---------- */
typedef struct { char magic[4]; u8 id[12]; u32 pc; int sp, fp; } savehdr;   /* id = release, serial, checksum */
static void story_id(u8 *id) { u32 i; for (i = 0; i < 2; i++) id[i] = (u8)rb(2 + i); for (i = 0; i < 6; i++) id[2 + i] = (u8)rb(0x12 + i); for (i = 0; i < 4; i++) id[8 + i] = (u8)rb(0x1a + i); }
static void sav_name(char *p)
{
	char *d = scpy(p, DIR); const char *s = Z.name;
	while (*s && *s != '.') *d++ = *s++;
	scpy(d, ".SAV");
}
static int do_save(void)
{
	savehdr h; char path[40]; const void *p[3]; int n[3];
	memcpy(h.magic, "ZSV1", 4); story_id(h.id); h.pc = Z.pc; h.sp = Z.sp; h.fp = Z.fp;
	p[0] = &h; n[0] = sizeof h; p[1] = Z.stk; n[1] = Z.sp * 2; p[2] = Z.dyn; n[2] = Z.dynsize;
	sav_name(path);
	return write_file(path, p, n, 3);
}
static int do_restore(void)
{
	savehdr h; u8 id[12]; char path[40]; int fd, i, ok, fl = rb(0x11);
	sav_name(path);
	fd = sys_open(path, 1);
	if (fd < 0) return 0;
	story_id(id);
	/* check everything that can be checked before touching the running game */
	ok = sys_read(fd, &h, sizeof h) == (int)sizeof h && h.magic[0] == 'Z' && h.magic[1] == 'S' && h.magic[2] == 'V' &&
	     h.magic[3] == '1' && h.sp >= 0 && h.sp <= STKW && h.fp >= 0 && h.fp <= h.sp &&
	     sys_get_filesize(fd) == (int)sizeof h + h.sp * 2 + Z.dynsize;
	for (i = 0; ok && i < 12; i++) if (h.id[i] != id[i]) ok = 0;
	if (ok) {
		if ((h.sp && sys_read(fd, Z.stk, h.sp * 2) != h.sp * 2) || sys_read(fd, Z.dyn, Z.dynsize) != Z.dynsize)
			fatal("Card error while restoring");
		Z.pc = h.pc; Z.sp = h.sp; Z.fp = h.fp;
		Z.dyn[0x11] = (u8)fl;
	}
	sys_close(fd);
	return ok;
}
static void restart(void)
{
	if (!read_at(0, Z.dyn, Z.dynsize)) { fatal("Can't read the story file"); return; }
	Z.dyn[1] &= 0x8f;                   /* no split screen, fixed-pitch font, status line available */
	Z.sp = Z.fp = 0; Z.pc = (u32)rw(6); Z.win = 0;
}
static int verify(void)
{
	u32 a, len = (u32)rw(0x1a) * 2; int s = 0; u8 *p = 0;
	if (len > Z.fsize) return 0;
	for (a = 0; a < len; a++) {          /* reads the file, not dynamic memory */
		if (!p || !(a & (PGSZ - 1))) p = page(a >> PGSH);
		if (a >= 64) s += p[a & (PGSZ - 1)];
	}
	return (s & 0xffff) == rw(0x1c);
}

/* ---------- the instruction loop ---------- */
static void op2(int op)
{
	int a = Z.a[0], b = Z.a[1], sa = (s16)a, sb = (s16)b, i, v; u32 p; u32 r;
	switch (op) {
	case 1: for (i = 1, v = 0; i < Z.n; i++) if (Z.a[i] == a) v = 1; branch(v); break;
	case 2: branch(sa < sb); break;
	case 3: branch(sa > sb); break;
	case 4: case 5: v = (s16)(getvi(a) + (op == 4 ? -1 : 1)); setvi(a, v); branch(op == 4 ? v < sb : v > sb); break;
	case 6: branch(rel(a, PARENT) == b); break;
	case 7: branch((a & b) == b); break;
	case 8: store(a | b); break;
	case 9: store(a & b); break;
	case 10: case 11: case 12:
		p = obj(a) + (u32)(b >> 3); v = rb(p); i = 0x80 >> (b & 7);
		if (op == 10) branch(v & i); else wb(p, op == 11 ? v | i : v & ~i);
		break;
	case 13: setvi(a, b); break;
	case 14: if (!Z.moved) Z.moved = (u8)a; take_out(a); setrel(a, SIBLING, rel(b, CHILD)); setrel(a, PARENT, b); setrel(b, CHILD, a); break;
	case 15: store(rw((u32)(a + 2 * b) & 0xffff)); break;
	case 16: store(rb((u32)(a + b) & 0xffff)); break;
	case 17:
		p = prop(a, b); v = rb(p);
		if ((v & 31) != b || !v) store(rw(Z.objs + (u32)(b - 1) * 2));
		else store((v >> 5) ? rw(p + 1) : rb(p + 1));
		break;
	case 18: p = prop(a, b); v = rb(p); store(v && (v & 31) == b ? (int)p + 1 : 0); break;
	case 19:
		if (!b) p = prop(a, 32);
		else { p = prop(a, b); p += (u32)(rb(p) >> 5) + 2; }
		store(rb(p) & 31); break;
	case 20: store(a + b); break;
	case 21: store(a - b); break;
	case 22: store(sa * sb); break;
	case 23: case 24:
		if (!sb) { fatal("Division by zero"); break; }
		v = (int)udivmod((u32)(sa < 0 ? -sa : sa), (u32)(sb < 0 ? -sb : sb), &r);
		if (op == 23) store((sa < 0) != (sb < 0) ? -v : v);
		else store(sa < 0 ? -(int)r : (int)r);
		break;
	default: fatal("Unknown instruction");
	}
}
static void op1(int op)
{
	int a = Z.a[0], v;
	switch (op) {
	case 0: branch(!a); break;
	case 1: case 2: v = rel(a, PARENT + op); store(v); branch(v); break;      /* sibling, child */
	case 3: store(rel(a, PARENT)); break;
	case 4: store(a ? (rb((u32)a - 1) >> 5) + 1 : 0); break;
	case 5: case 6: setvi(a, getvi(a) + (op == 5 ? 1 : -1)); break;
	case 7: zstr((u32)a, 0); break;
	case 9: take_out(a); break;
	case 10: print_obj(a); break;
	case 11: ret(a); break;
	case 12: Z.pc += (u32)((s16)a - 2); break;
	case 13: zstr((u32)a * 2, 0); break;
	case 14: store(getvi(a)); break;
	case 15: store(~a); break;
	default: fatal("Unknown instruction");
	}
}
static void op0(int op)
{
	switch (op) {
	case 0: ret(1); break;
	case 1: ret(0); break;
	case 2: Z.pc = zstr(Z.pc, 0); break;
	case 3: Z.pc = zstr(Z.pc, 0); outc(13); ret(1); break;
	case 4: break;
	case 5: branch(do_save()); break;    /* the saved pc is at this branch, so RESTORE continues as "save worked" */
	case 6: if (do_restore()) branch(1); else branch(0); break;
	case 7: flush_word(); restart(); break;
	case 8: ret(pop()); break;
	case 9: pop(); break;
	case 10: Z.halt = 2; break;
	case 11: outc(13); break;
	case 12: status(); break;
	case 13: branch(verify()); break;
	default: fatal("Unknown instruction");
	}
}
static void opv(int op)
{
	int a = Z.a[0], b = Z.a[1], c = Z.a[2]; u32 p, r;
	switch (op) {
	case 0: call(); break;
	case 1: ww((u32)(a + 2 * b) & 0xffff, c); break;
	case 2: wb((u32)(a + b), c); break;
	case 3:
		p = prop(a, b);
		if (!rb(p) || (rb(p) & 31) != b) { fatal("No such property"); break; }
		if (rb(p) >> 5) ww(p + 1, c); else wb(p + 1, c);
		break;
	case 4: sread(); break;
	case 5: outc(a); break;
	case 6: outn((s16)a); break;
	case 7:
		if ((s16)a <= 0) { if (a) Z.rnd = (u32)a; store(0); break; }
		Z.rnd = Z.rnd * 1103515245u + 12345u;
		udivmod((Z.rnd >> 16) & 0x7fff, (u32)a, &r);
		store((int)r + 1); break;
	case 8: push(a); break;
	case 9: setvi(a, pop()); break;
	case 10: break;
	case 11: flush_word(); Z.win = a; break;
	case 19: case 20: case 21: break;    /* transcript, command file, sound: not supported, safe to ignore */
	default: fatal("Unknown instruction");
	}
}
static void operand(int type)
{
	int v;
	if (type == 0) { v = fetch(); v = v << 8 | fetch(); }
	else if (type == 1) v = fetch();
	else v = getv(fetch());
	Z.a[Z.n++] = v & 0xffff;
}
__attribute__((noinline)) static void run(void)       /* smaller this way */
{
	while (!Z.halt) {
		int op = fetch(), t, s;
		Z.n = 0;
#ifdef HOST
		Z.instrs++;
#endif
		if (op < 0x80) { operand(op & 0x40 ? 2 : 1); operand(op & 0x20 ? 2 : 1); op2(op & 31); }
		else if (op < 0xb0) { operand((op >> 4) & 3); op1(op & 15); }
		else if (op < 0xc0) op0(op & 15);
		else {
			t = fetch();
			for (s = 6; s >= 0 && ((t >> s) & 3) != 3; s -= 2) operand((t >> s) & 3);
			if (op < 0xe0) op2(op & 31); else opv(op & 31);
		}
	}
}

/* ---------- start-up ---------- */
static int open_story(void)
{
	char path[40]; char *top; u8 h[64]; int room;
	scpy(scpy(path, DIR), Z.name);
	Z.halt = 0; Z.dynsize = 0; Z.wlen = 0; Z.tick = 0; Z.last[0] = 0; Z.win = 0; Z.me = Z.moved = 0;
	Z.fd = sys_open(path, 1);
	if (Z.fd < 0) { fatal("Can't open the story file"); return 0; }
	Z.fsize = (u32)sys_get_filesize(Z.fd);
	if (sys_read(Z.fd, h, 64) != 64 || h[0] != 3) { fatal("Only version 3 stories (.Z3) are supported"); return 0; }
	Z.dynsize = h[14] << 8 | h[15];
	Z.dyn = (u8 *)heap + ((sizeof(zstate) + 3) & ~3u);
	Z.pages = Z.dyn + ((Z.dynsize + 3) & ~3);
	top = HEAP_END;
	room = (int)(top - (char *)Z.pages);
	Z.npg = room >> PGSH;
	if (room < 0 || Z.npg < MINPG) { fatal("This story needs more memory than there is"); return 0; }
	if (Z.npg > MAXPG) Z.npg = MAXPG;
	memset(Z.pgno, 0xff, sizeof Z.pgno); memset(Z.pgage, 0, sizeof Z.pgage);
	Z.lastno = 0xffffffff;
	Z.dict = h[8] << 8 | h[9]; Z.objs = h[10] << 8 | h[11];
	Z.globals = h[12] << 8 | h[13]; Z.abbr = h[24] << 8 | h[25];
	restart();
	return !Z.halt;
}
static void no_keys(const char *why)
{
	cls();
	outs("EXZIM - Infocom text adventures on the EX-word\n\n"); outs(why);
	outs("\n\nRun KEYMAP from the launcher first. It asks you to press each key once and saves the answers on the "
	     "card for EXZIM and other programs.\n\nPress any key to go back to the launcher.");
	flush_word(); get_key();
}
static int before(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (u8)*a < (u8)*b; }
/* list the stories by name; returns 1 with Z.name set, or 0 to leave */
static int pick(void)
{
	char (*g)[16] = (char (*)[16])(heap + ((sizeof(zstate) + 3) & ~3u)), nm[64];   /* no game is running: borrow its memory */
	int n = 0, h, i, l, sel = 0, top, k, bad = 0; u32 attr = 0;
	if (sys_findfirst(DIR "*.*", &h, nm, &attr) == 0) {
		do {
			for (l = 0; nm[l]; l++) ;
			if (l > 3 && l < 13 && nm[0] != '.' && nm[0] != '_' && nm[l - 3] == '.' && (nm[l - 2] | 32) == 'z' && nm[l - 1] == '3' && n < MAXGAMES) {
				for (i = n++; i && before(nm, g[i - 1]); i--) memcpy(g[i], g[i - 1], 16);
				scpy(g[i], nm);
			}
			attr = 0;
		} while (sys_findnext(h, nm, &attr) == 0);
		sys_findclose(h);
	}
	while (sel < n && before(g[sel], Z.name)) sel++;     /* start at the game you just left */
	for (;;) {
		/* entry n is "back". The choice stays in the middle except near the ends of the list */
		top = sel - LISTROWS / 2;
		if (top > n + 1 - LISTROWS) top = n + 1 - LISTROWS;
		if (top < 0) top = 0;
		cls();
		if (Z.panel) p_draw("EXZIM", "", (char *)"");
		outs("EXZIM - Infocom text adventures on the EX-word\n\n");
		if (!n) outs("No stories found. Put .Z3 files in the GAMES folder on the card.\n\n");
		for (i = top; i <= n && i < top + LISTROWS; i++) {
			outs(i == sel ? "> " : ". ");
			outs(i < n ? g[i] : "[ Back to launcher ]");
			if ((i == top && top) || (i == top + LISTROWS - 1 && i < n)) outs("  (more)");
			outc(13);
		}
		outs("\nUP / DOWN = choose, LEFT / RIGHT = page, ENTER = start\n\nIn a game: SHIFT then Q-P = 1-0, SHIFT A = . SHIFT K = ? UP = last "
		     "command, DOWN = clear the line. SAVE keeps one file per story. QUIT ends.");
		flush_word(); Z.lines = 0;
		k = get_key();
		if (k == K_UP) sel = sel ? sel - 1 : n;
		else if (k == K_DOWN) sel = sel < n ? sel + 1 : 0;
		else if (k == K_LEFT || k == K_PGUP) { sel -= LISTROWS; if (sel < 0) sel = 0; }
		else if (k == K_RIGHT || k == K_PGDN) { sel += LISTROWS; if (sel > n) sel = n; }
		else if (k == K_ENTER) {
			if (sel < n) { scpy(Z.name, g[sel]); return 1; }
			return 0;
		}
		/* a map from another model could leave you with no way out: five unknown keys in a row and we leave */
		if (k >= 0) bad = 0; else if (++bad == 5) { no_keys("These keys aren't in the card's key map."); return 0; }
	}
}
int exzim_main(u32 *os_arg, u32 dispatcher) __attribute__((used));
int exzim_main(u32 *os_arg, u32 dispatcher)
{
#ifndef HOST
	zstate *os_r13 = zp;
	zp = (zstate *)heap;
#endif
	(void)os_arg; (void)dispatcher;
	memset(&Z, 0, sizeof Z);
	Z.fd = -1; Z.rnd = *RSEC;
	fill(0, 0, 528, 320, C_BG);
	keys_start();
	Z.panel = (u8)ss_open(&Z.ss);
	if (!load_keys()) no_keys("There is no key map on this card yet.");
	else while (pick()) {
		cls();
		if (open_story()) run();
		if (Z.fd >= 0) { sys_close(Z.fd); Z.fd = -1; }
		Z.win = 0;
		outs("\n[Press a key]"); flush_word();
		get_key();
	}
	if (Z.panel) ss_close(&Z.ss);
	fill(0, 0, 528, 320, C_BG);
#ifndef HOST
	zp = os_r13;
#endif
	return -2;
}
