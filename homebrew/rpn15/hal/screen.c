/* screen.c - the calculator on the main screen: a display with the stack above it, and a picture of the 15C's keys with the EX-word's key for
 * each. Only what has changed is drawn again. */
#include "ex.h"
#include <string.h>
#include "font.h"

/* our own characters, 1-11 in prog.h: ≠  x̄  ŷ  ⁻¹  ×  ≷  ˣ  Δ  -  -  ∫ */
static const u8 own[11][12] = {
	{ 0, 0, 0x08, 0x08, 0xf8, 0x10, 0x20, 0xf8, 0x40, 0x40, 0, 0 },
	{ 0, 0, 0xf8, 0, 0x88, 0x50, 0x20, 0x50, 0x88, 0, 0, 0 },
	{ 0, 0x20, 0x50, 0, 0x88, 0x88, 0x88, 0x98, 0x68, 0x08, 0x70, 0 },
	{ 0, 0x10, 0x30, 0x10, 0xd0, 0x10, 0x38, 0, 0, 0, 0, 0 },
	{ 0, 0, 0, 0x88, 0x50, 0x20, 0x50, 0x88, 0, 0, 0, 0 },
	{ 0, 0xc0, 0x30, 0x08, 0x30, 0xd8, 0x60, 0x80, 0x60, 0x18, 0, 0 },
	{ 0, 0, 0x90, 0x90, 0x60, 0x90, 0x90, 0, 0, 0, 0, 0 },
	{ 0, 0, 0, 0x20, 0x20, 0x50, 0x50, 0x88, 0x88, 0xf8, 0, 0 },
	{ 0 }, { 0 },
	{ 0, 0x10, 0x28, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0xa0, 0x40, 0 },
};
const u8 *glyph(int ch) { return ch >= 1 && ch <= 11 ? own[ch - 1] : font6x12[ch & 255]; }
void text_in(int x, int y, int chars, const char *s, u16 fg, u16 bg)
{
	int r, i, b, n = (int)strlen(s); static const u8 none[12];
	if (x + chars * 6 > 528) chars = (528 - x) / 6;
	if (chars < 1) return;
	win((u16)x, (u16)y, (u16)(chars * 6), 12);
	for (r = 0; r < 12; r++) for (i = 0; i < chars; i++) { u8 g = (i < n ? glyph((u8)s[i]) : none)[r]; for (b = 7; b > 1; b--) lw(g >> b & 1 ? fg : bg); }
}
void text(int x, int y, const char *s, u16 fg, u16 bg) { text_in(x, y, (int)strlen(s), s, fg, bg); }
static void text8(int x, int y, int chars, const char *s, u16 fg, u16 bg)       /* 8 x 12, plain ASCII */
{
	int r, i, b, n = (int)strlen(s);
	win((u16)x, (u16)y, (u16)(chars * 8), 12);
	for (r = 0; r < 12; r++) for (i = 0; i < chars; i++) {
		u8 g = i < n && s[i] >= ' ' ? font8x12[(s[i] - ' ') * 12 + r] : 0;
		for (b = 7; b >= 0; b--) lw(g >> b & 1 ? fg : bg);
	}
}

/* ---------- the 15C's keys ---------- */
const u8 face_code[4][10] = {
	{ 11, 12, 13, 14, 15, 16, 7, 8, 9, 10 }, { 21, 22, 23, 24, 25, 26, 4, 5, 6, 20 },
	{ 31, 32, 33, 34, 35, 36, 1, 2, 3, 30 }, { 41, 42, 43, 44, 45, 36, 0, 48, 49, 40 },
};
const char *const face[3][40] = {
	{ "\xfbx", "e\7", "10\7", "y\7", "1/x", "CHS", "7", "8", "9", "\xf6",  "SST", "GTO", "SIN", "COS", "TAN", "EEX", "4", "5", "6", "\5",
	  "R/S", "GSB", "R\x19", "x\6y", "\x1b", "ENTER", "1", "2", "3", "-",  "MENU", "f", "g", "STO", "RCL", "ENTER", "0", ".", "\xe4+", "+" },
	{ "A", "B", "C", "D", "E", "MATRIX", "FIX", "SCI", "ENG", "SOLVE",  "LBL", "HYP", "DIM", "(i)", "I", "RESULT", "x\6", "DSE", "ISG", "\13",
	  "PSE", "CLR \xe4", "CLR PRGM", "CLR REG", "PREFIX", "RAN#", "\x1aR", "\x1aH.MS", "\x1aRAD", "Re\6Im",  "", "", "", "FRAC", "USER", "", "x!", "\3,r", "L.R.", "Py,x" },
	{ "x\xfd", "LN", "LOG", "%", "\10%", "ABS", "DEG", "RAD", "GRD", "x\xf3y",  "BST", "HYP\4", "SIN\4", "COS\4", "TAN\4", "\xe3", "SF", "CF", "F?", "x=0",
	  "P/R", "RTN", "R\x18", "RND", "CLx", "LSTx", "\x1aP", "\x1aH", "\x1a" "DEG", "TEST",  "", "", "", "INT", "MEM", "", "\2", "s", "\xe4-", "Cy,x" },
};
/* the EX-word's key for each: "^" means with SHIFT */
static const char *const pc[40] = { "^R", "^N", "^Y", "^X", "^V", "A", "U", "I", "O", "Z",  "L", "H", "^S", "^O", "^T", "N", "R", "T", "Y", "X",
	"K", "J", "\x19", "\x1a", "Del", "Ent", "Q", "W", "E", "C",  "Back", "F", "G", "S", "D", "Ent", "P", "B", "M", "V" };
#define FX 4
#define FY 126
#define FW 52
#define FH 48
#define GOLD 0x9a00
#define CAP  0xe71c
static void put_key(int i)
{
	int x = FX + i % 10 * FW, y = FY + i / 10 * FH, h = i == 25 ? 22 + FH : 22; u16 bg = i == 31 ? 0xfe8c : i == 32 ? 0xaedf : CAP;
	const char *k = pc[i];
	if (i == 35) return;                            /* ENTER is two rows high */
	fill((u16)(x + 1), (u16)(y + 12), FW - 3, (u16)h, C_DIM);
	fill((u16)(x + 2), (u16)(y + 13), FW - 5, (u16)(h - 2), bg);
	text(x + 5, y + 17, face[0][i], C_FG, bg);
	{ char s[8]; int l = 0; for (; *k; k++) s[l++] = *k == '^' ? '\x18' : *k; s[l] = 0; text(x + FW - 4 - l * 6, i == 25 ? y + 34 : i == 30 ? y : y + 17, s, C_DIM, i == 30 ? C_BG : bg); }
	text(x + (FW - (int)strlen(face[1][i]) * 6) / 2, y, face[1][i], GOLD, C_BG);
	text(x + (FW - (int)strlen(face[2][i]) * 6) / 2, y + 12 + h, face[2][i], C_HI, C_BG);
}

/* ---------- the big display ---------- */
#define DX 12
#define DY 66
#define DW 28                                           /* one character, with its point */
#define DH 44
#define DN 18
static u8 shape[DH][DW];                                /* which part of the character this pixel is: 1-7 = a-g, 8 the point, 9 the comma's tail */
static void make_shapes(void)
{
	static const struct { signed char v, x0, y0, len; } seg[7] = {   /* v: vertical */
		{ 0, 3, 4, 14 }, { 1, 18, 5, 13 }, { 1, 18, 20, 13 }, { 0, 3, 34, 14 }, { 1, 2, 20, 13 }, { 1, 2, 5, 13 }, { 0, 3, 19, 14 } };
	int s, a, b, x, y;
	for (s = 0; s < 7; s++) for (b = -2; b <= 2; b++) for (a = (b < 0 ? -b : b) - 1; a <= seg[s].len - (b < 0 ? -b : b) + 1; a++) {
		x = seg[s].v ? seg[s].x0 + b : seg[s].x0 + a; y = seg[s].v ? seg[s].y0 + a : seg[s].y0 + b;
		x += (DH - y) / 13;                     /* leaning a little, like the real one */
		if (x >= 0 && x < DW && y >= 0 && y < DH && !shape[y][x]) shape[y][x] = (u8)(s + 1);
	}
	for (y = 33; y < 37; y++) for (x = 22; x < 26; x++) shape[y][x] = 8;
	for (y = 37; y < 42; y++) for (x = 22; x < 24 + (y < 39); x++) shape[y][x] = 9;
}
static int parts(char c)
{
	static const u8 digit[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
	static const char l[] = "AbCdErounig-"; static const u8 lp[] = { 0x77, 0x7c, 0x39, 0x5e, 0x79, 0x50, 0x5c, 0x1c, 0x54, 0x10, 0x6f, 0x40 };
	const char *p;
	if (c >= '0' && c <= '9') return digit[c - '0'];
	if (c == 'B') c = 'b';
	if (c == 'D') c = 'd';
	p = strchr(l, c);
	return c && p ? lp[p - l] : 0;
}
static u16 big_seen[DN]; static char shown[24];       /* shown: what it says, for the tests */
static void big(const char *s)
{
	int i, x, y; u16 m;
	strncpy(shown, s, sizeof shown - 1);
	for (i = 0; i < DN; i++) {
		m = 0;
		if (*s == '.' || *s == ',') m = 0; else if (*s) m = (u16)parts(*s++);
		if (*s == '.') { m |= 0x80; s++; } else if (*s == ',') { m |= 0x180; s++; }
		if (m == big_seen[i]) continue;
		big_seen[i] = m;
		win((u16)(DX + i * DW), DY, DW, DH);
		for (y = 0; y < DH; y++) for (x = 0; x < DW; x++) lw(shape[y][x] && m >> (shape[y][x] - 1) & 1 ? C_FG : C_BG);
	}
}

/* ---------- small fields that remember what they show ---------- */
static struct field { char s[88]; u16 fg; } was[12];
static void field(int id, int x, int y, int chars, const char *s, u16 fg, bool wide)
{
	if (!strcmp(was[id].s, s) && was[id].fg == fg) return;
	strncpy(was[id].s, s, sizeof was[id].s - 1); was[id].fg = fg;
	if (wide) text8(x, y, chars, s, fg, id ? C_BG : C_SEL); else text_in(x, y, chars, s, fg, id < 2 ? C_SEL : C_BG);
}
static char *add(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }
static char *addn(char *o, int n, int least)
{
	char t[12]; int l = 0;
	do { t[l++] = (char)('0' + n % 10); n /= 10; } while (n || l < least);
	while (l) *o++ = t[--l];
	*o = 0;
	return o;
}
static void codes(char *o, int line)                    /* "001-42,21,11" */
{
	ins i = C.prog[line]; int j, k, n = 0; char t[20], *p = t;
	o = addn(o, line, 3); *o++ = '-'; *o = 0;
	if (!line) return;
	for (j = 0; j < 3; j++) {
		k = (int)(i >> (8 * j) & 255);
		if (k == 255) break;
		if (j) *p++ = n || (i >> 16 & 255) != 255 ? ',' : ' ';
		if (k >= 50) { *p++ = '.'; *p++ = (char)('0' + k - 50); }
		else p = addn(p, k, 1);
	}
	*p = 0;
	for (j = (int)(p - t); j < 6; j++) *o++ = ' ';
	add(o, t);
}
static void line_text(char *o, int line)
{
	char s[24], *p; prog_name(s, C.prog[line]);
	p = addn(o, line, 3); p = add(p, "  "); if (line) add(p, s); else add(p, C.lines ? "(start)" : "(no program)");
}
static void labelled(char *o, const char *l, num v) { o = add(o, l); calc_number(o, v); }

static void status(void)
{
	char s[90], *o = s, n[50]; int i, f = C.seqn && (C.seq[0] == K_F || (C.seq[0] == K_GSB && C.seqn == 1 && 0)), g = C.seqn && C.seq[0] == K_G;
	*o = 0;
	o = add(o, in_shift() ? " SHIFT" : "      "); o = add(o, C.user ? "  USER" : "      ");
	o = add(o, C.unit == RAD ? "  RAD " : C.unit == GRD ? "  GRAD" : "  DEG "); o = add(o, C.flag[8] ? "  C" : "   "); o = add(o, C.prgm ? "  PRGM" : "      ");
	o = add(o, "   ");
	if (C.seqn == 2 && C.seq[0] == K_G && C.seq[1] == K_SUB) add(o, "0:\1" "0 1:>0 2:<0 3:\xf2" "0 4:\xf3" "0 5:=y 6:\1y 7:>y 8:<y 9:\xf2" "y");
	else if (C.seqn) {
		if (C.seq[0] == K_GTO && C.seqn == 2) { o = add(o, "GTO line "); if (C.lined) addn(o, C.line, C.lined); }
		else if (C.seqn == 1 && (f || g)) add(o, f ? "f" : "g");
		else {
			ins t = 0xffffff;
			for (i = 0; i < C.seqn; i++) t = (t & ~(255u << (8 * i))) | (ins)C.seq[i] << (8 * i);
			if (C.seq[0] == K_GSB || C.seq[0] == K_GTO || C.seq[0] == K_STO || C.seq[0] == K_RCL || C.seqn > 1) {
				/* the name without the part that is still to come */
				static const char *const first[4] = { "GTO ", "GSB ", "STO ", "RCL " };
				if (C.seqn == 1) add(o, first[C.seq[0] == K_GTO ? 0 : C.seq[0] == K_GSB ? 1 : C.seq[0] == K_STO ? 2 : 3]);
				else if (C.seq[C.seqn - 1] == K_DOT) add(o, "... .");
				else if (C.seq[0] == K_F && C.seq[1] == K_GTO) add(o, "HYP ");
				else if (C.seq[0] == K_G && C.seq[1] == K_GTO) add(o, "HYP\4 ");
				else { prog_name(n, t); add(o, n); }
			}
		}
		o += strlen(o); *o++ = ' '; *o++ = '_'; *o = 0;
	} else if (C.err == NO_ERR && C.flag[9]) add(o, "overflow or flag 9: press \x1b");
	else if (*prog_doc) { char k; int from = 0; while ((from = prog_text(from, &k, n, sizeof n)) && k != 'T') ; if (from) add(o, n); }
	field(0, 0, 2, 87, s, C_HI, false);
}

void calc_refresh(int what)
{
	char s[90], *o; int i, page;
	status();
	page = C.seqn == 1 && C.seq[0] == K_F ? PAD_F : (C.seqn == 1 && C.seq[0] == K_G) || (C.seqn == 2 && C.seq[1] == K_G) ? PAD_G : PAD_PLAIN;
	if (C.seqn == 1 && C.user && C.seq[0] == K_F) page = PAD_F;
	/* keys that want a letter: show the letters */
	pad_show(page);
	if (C.prgm) {
		for (i = 0; i < 3; i++) {
			int l = C.pc - 3 + i, m = C.pc + 1 + i;
			*s = 0; if (l >= 0) line_text(s, l);
			field(2 + i, 14, 22 + i * 14, 40, s, C_DIM, false);
			*s = 0; if (m <= C.lines) line_text(s, m);
			field(5 + i, 282, 22 + i * 14, 40, s, C_DIM, false);
		}
		codes(s, C.pc);
		if (what == SHOW_MEM) { o = addn(s, C.dd, 1); o = add(o, "  "); o = addn(o, MAXREG - calc_used(), 1); o = add(o, "  "); addn(o, C.lines, 1); }
		big(s);
		*s = 0; if (C.pc) prog_name(s, C.prog[C.pc]);
		field(8, 366, 82, 25, s, C_FG, false);
		return;
	}
	field(8, 366, 82, 25, "", C_FG, false);
	if (what != SHOW_RUNNING) {
		static const char *const names[3] = { "T ", "Z ", "Y " };
		for (i = 0; i < 3; i++) { labelled(s, names[i], C.st[3 - i]); field(2 + i, 14, 22 + i * 14, 30, s, C_FG, true); }
		labelled(s, "LSTx ", C.lx); field(5, 282, 22, 30, s, C_DIM, true);
		labelled(s, "I    ", C.I); field(6, 282, 36, 30, s, C_DIM, true);
		if (C.flag[8]) labelled(s, "Im X ", C.im[0]); else { o = add(s, "Line "); addn(o, C.pc, 3); }
		field(7, 282, 50, 30, s, C.flag[8] ? C_FG : C_DIM, true);
	}
	switch (what) {
	case SHOW_RUNNING: strcpy(s, "  running"); break;
	case SHOW_BLANK: *s = 0; break;
	case SHOW_MANTISSA: { uint64_t m = C.st[0].m; for (i = 10; i--; m = m % 100000000000000000ull * 10) s[10 - 1 - i] = (char)('0' + m / 100000000000000000ull); s[10] = 0; } break;
	case SHOW_IMAGINARY: calc_number(s, C.im[0]); break;
	case SHOW_MEM: o = addn(s, C.dd, 1); o = add(o, "  "); o = addn(o, MAXREG - calc_used(), 1); o = add(o, "  "); addn(o, C.lines, 1); break;
	default: calc_display(s);
	}
	if (s[0] != '-') { memmove(s + 1, s, strlen(s) + 1); s[0] = ' '; }     /* the sign has its own place */
	big(s);
}
void calc_screen(void)
{
	int i; static bool ready;
	if (!ready) { make_shapes(); ready = true; }
	fill(0, 0, 528, 320, C_BG);
	fill(0, 0, 528, 16, C_SEL);
	fill(6, 64, 516, 1, C_DIM); fill(6, 112, 516, 1, C_DIM); fill(6, 64, 1, 49, C_DIM); fill(521, 64, 1, 49, C_DIM);
	memset(was, 0, sizeof was);
	memset(big_seen, 0, sizeof big_seen);
	for (i = 0; i < 40; i++) put_key(i);
	text(FX + 3, FY - 12, "\x18 = SHIFT  \x18 A-E  L LN  G LOG  Q x\xfd  P \xe3  M MATRIX  H HYP  F FIX  K SOLVE  Z \13  W LBL  U USER", C_DIM, C_BG);
}
