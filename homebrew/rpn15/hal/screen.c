/* screen.c - the calculator on the main screen: a display with the stack above it, and a picture of the 15C's or 16C's keys with the EX-word's key for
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

/* ---------- the calculator's keys ---------- */
int face_code(int i)                                    /* row and column, but digits are 0-9. The same places on both calculators */
{
	int row = i / 10, col = i % 10;
	if (i == 35) return K_ENT;
	if (row < 3 && col > 5 && col < 9) return 7 - 3 * row + col - 6;
	return i == 36 ? 0 : (row + 1) * 10 + (col + 1) % 10;
}
static const char *const face[2][3][40] = { {
	{ "\xfbx", "e\7", "10\7", "y\7", "1/x", "CHS", "7", "8", "9", "\xf6",  "SST", "GTO", "SIN", "COS", "TAN", "EEX", "4", "5", "6", "\5",
	  "R/S", "GSB", "R\x19", "x\6y", "\x1b", "ENTER", "1", "2", "3", "-",  "MENU", "f", "g", "STO", "RCL", "ENTER", "0", ".", "\xe4+", "+" },
	{ "A", "B", "C", "D", "E", "MATRIX", "FIX", "SCI", "ENG", "SOLVE",  "LBL", "HYP", "DIM", "(i)", "I", "RESULT", "x\6", "DSE", "ISG", "\13",
	  "PSE", "CLR \xe4", "CLR PRGM", "CLR REG", "PREFIX", "RAN#", "\x1aR", "\x1aH.MS", "\x1aRAD", "Re\6Im",  "", "", "", "FRAC", "USER", "", "x!", "\3,r", "L.R.", "Py,x" },
	{ "x\xfd", "LN", "LOG", "%", "\10%", "ABS", "DEG", "RAD", "GRD", "x\xf3y",  "BST", "HYP\4", "SIN\4", "COS\4", "TAN\4", "\xe3", "SF", "CF", "F?", "x=0",
	  "P/R", "RTN", "R\x18", "RND", "CLx", "LSTx", "\x1aP", "\x1aH", "\x1a" "DEG", "TEST",  "", "", "", "INT", "MEM", "", "\2", "s", "\xe4-", "Cy,x" },
}, {
	{ "A", "B", "C", "D", "E", "F", "7", "8", "9", "\xf6",  "GSB", "GTO", "HEX", "DEC", "OCT", "BIN", "4", "5", "6", "\5",
	  "R/S", "SST", "R\x19", "x\6y", "\x1b", "ENTER", "1", "2", "3", "-",  "MENU", "f", "g", "STO", "RCL", "ENTER", "0", ".", "CHS", "+" },
	{ "SL", "SR", "RL", "RR", "RLn", "RRn", "MASKL", "MASKR", "RMD", "XOR",  "x\6(i)", "x\6I", "SHOW HEX", "SHOW DEC", "SHOW OCT", "SHOW BIN", "SB", "CB", "B?", "AND",
	  "(i)", "I", "CLR PRGM", "CLR REG", "PREFIX", "WINDOW", "1's", "2's", "UNSGN", "NOT",  "", "", "", "WSIZE", "FLOAT", "", "MEM", "STATUS", "EEX", "OR" },
	{ "LJ", "ASR", "RLC", "RRC", "RLCn", "RRCn", "#B", "ABS", "DBLR", "DBL\xf6",  "RTN", "LBL", "DSZ", "ISZ", "\xfbx", "1/x", "SF", "CF", "F?", "DBL\5",
	  "P/R", "BST", "R\x18", "PSE", "CLx", "LSTx", "x\xf3y", "x<0", "x>y", "x>0",  "", "", "", "<", ">", "", "x\1y", "x\1" "0", "x=y", "x=0" },
} };
/* the EX-word's key for each: "^" means with SHIFT */
static const char *const pc[2][40] = { { "^R", "^N", "^Y", "^X", "^V", "A", "U", "I", "O", "Z",  "L", "H", "^S", "^O", "^T", "N", "R", "T", "Y", "X",
	"K", "J", "\x19", "\x1a", "Del", "Ent", "Q", "W", "E", "C",  "Back", "F", "G", "S", "D", "Ent", "P", "B", "M", "V",
}, { "^A", "^B", "^C", "^D", "^E", "^F", "U", "I", "O", "Z",  "J", "H", "M", "N", "^M", "^N", "R", "T", "Y", "X",
	"K", "L", "\x19", "\x1a", "Del", "Ent", "Q", "W", "E", "C",  "Back", "F", "G", "S", "D", "Ent", "P", "B", "A", "V",
} };
#define FX 4
#define FY 126
#define FW 52
#define FH 48
#define GOLD 0x9a00
#define CAP  0xe71c
void face_key(int i, bool down)
{
	int x = FX + i % 10 * FW, y = FY + i / 10 * FH, h = i == 25 ? 22 + FH : 22; u16 bg = i == 31 ? 0xfe8c : i == 32 ? 0xaedf : CAP, fg = C_FG, dim = C_DIM;
	const char *k = pc[m16][i];
	if (i == 35) return;                            /* ENTER is two rows high */
	if (down) { fg = dim = C_BG; bg = C_FG; }
	fill((u16)(x + 1), (u16)(y + 12), FW - 3, (u16)h, C_DIM);
	fill((u16)(x + 2), (u16)(y + 13), FW - 5, (u16)(h - 2), bg);
	text(x + 5, y + 17, face[m16][0][i], fg, bg);
	{ char s[8]; int l = 0; for (; *k; k++) s[l++] = *k == '^' ? '\x18' : *k; s[l] = 0; text(x + FW - 4 - l * 6, i == 25 ? y + 34 : i == 30 ? y : y + 17, s, i == 30 ? C_DIM : dim, i == 30 ? C_BG : bg); }
	text(x + (FW - (int)strlen(face[m16][1][i]) * 6) / 2, y, face[m16][1][i], GOLD, C_BG);
	text(x + (FW - (int)strlen(face[m16][2][i]) * 6) / 2, y + 12 + h, face[m16][2][i], C_HI, C_BG);
}
int face_at(int x, int y)
{
	int i;
	if (x < FX || x >= FX + 10 * FW || y < FY || y >= FY + 4 * FH) return -1;
	i = (y - FY) / FH * 10 + (x - FX) / FW;
	return i == 35 ? 25 : i;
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
	static const char l[] = "AbCdErounig-hFP"; static const u8 lp[] = { 0x77, 0x7c, 0x39, 0x5e, 0x79, 0x50, 0x5c, 0x1c, 0x54, 0x10, 0x6f, 0x40, 0x74, 0x71, 0x73 };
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
static struct field { char s[88]; u16 fg; } was[16];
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
	char s[24], *p; prog_name(s, m16 ? J.prog[line] : C.prog[line]);
	p = addn(o, line, 3); p = add(p, "  "); if (line) add(p, s); else add(p, (m16 ? J.lines : C.lines) ? "(start)" : "(no program)");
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

/* ---------- the 16C ---------- */
static char *title(char *o) { char k, n[50]; int from = 0; if (!*prog_doc) return o; while ((from = prog_text(from, &k, n, sizeof n)) && k != 'T') ; return from ? add(o, n) : o; }
static void status16(void)
{
	char s[120], *o = s; ins t = 0xffffff;
	o = add(o, in_shift() ? " SHIFT  " : "        ");
	o = add(o, J.sign == ONES ? "1's compl  " : J.sign == TWOS ? "2's compl  " : "unsigned   ");
	o = addn(o, J.ws, 2); o = add(o, " bits");
	o = add(o, J.flt ? "  FLOAT" : "       ");
	o = add(o, J.flag[4] ? "  C" : "   "); o = add(o, J.flag[5] ? "  G" : "   "); o = add(o, J.prgm ? "  PRGM   " : "         ");
	if (J.pend || J.shift) {
		if (J.pend == J_GTO && J.dot) { o = add(o, "GTO line "); if (J.lined) o = addn(o, J.line, J.lined); }
		else if (J.pend) {
			t = J.pend2 ? KEY2(J.pend, J.pend2) : KEY1(J.pend);
			prog_name(o, t); o += strlen(o);
			if (J.dot) *o++ = '.';
			*o++ = ' ';
		}
		if (J.shift) *o++ = J.shift == J_F ? 'f' : 'g';
		*o++ = ' '; *o++ = '_'; *o = 0;
	} else title(o);
	s[87] = 0;
	field(0, 0, 2, 87, s, C_HI, false);
}
static void names16(char *o, const char *l, uint64_t v)         /* too long in binary: then in hexadecimal */
{
	o = add(o, l);
	if (!J.flt && J.base == 2 && J.ws > 24) { calc16_number(o, v, 16); strcat(o, " h"); }
	else calc16_number(o, v, J.base);
}
static void other_bases(char *o)                                /* X in the bases that the display doesn't show */
{
	uint64_t v = J.st[0]; int i;
	*o = 0;
	if (J.flt) return;
	if (J.base != 16) { o = add(o, "HEX "); calc16_number(o, v, 16); o += strlen(o); o = add(o, "   "); }
	if (J.base != 10) { o = add(o, "DEC "); calc16_number(o, v, 10); o += strlen(o); o = add(o, "   "); }
	if (J.base == 2 || J.ws > 32) return;
	o = add(o, "BIN ");
	for (i = J.ws - 1; i >= 0; i--) { *o++ = (char)('0' + (int)(v >> i & 1)); if (i && i % 4 == 0) *o++ = ' '; }
	*o = 0;
}
static void refresh16(int what)
{
	static bool listing; char s[120]; int i;
	status16();
	pad_show(J.shift == J_F ? PAD_F : J.shift == J_G ? PAD_G : PAD_PLAIN);
	if (J.prgm != listing) { listing = J.prgm; fill(12, 20, 504, 43, C_BG); memset(was + 2, 0, sizeof was - 2 * sizeof *was); }
	if (J.prgm) {
		for (i = 0; i < 3; i++) {
			int l = J.pc - 3 + i, m = J.pc + 1 + i;
			*s = 0; if (l >= 0) line_text(s, l);
			field(2 + i, 14, 22 + i * 14, 40, s, C_DIM, false);
			*s = 0; if (m <= J.lines) line_text(s, m);
			field(5 + i, 282, 22 + i * 14, 40, s, C_DIM, false);
		}
	} else if (what != SHOW_RUNNING) {
		static const char *const n[3] = { "T ", "Z ", "Y " };
		for (i = 0; i < 3; i++) { names16(s, n[i], J.st[3 - i]); field(2 + i, 14 + i * 172, 22, 28, s, C_FG, false); }
		names16(s, "LSTx ", J.lx); field(5, 14, 36, 28, s, C_DIM, false);
		if (J.flt) { uint64_t v = J.I.lo; bool ok = !(v >> 56); for (i = 0; i < 14; i++) if ((v >> (4 * i) & 15) > 9) ok = false; if (ok) calc16_number(add(s, "I "), v, 10); else strcpy(s, "I (a whole number)"); }
		else names16(s, "I ", J.I.lo & (J.ws == 64 ? ~0ull : (1ull << J.ws) - 1));
		field(6, 186, 36, 28, s, C_DIM, false);
		strcpy(s, "Line "); if (J.pc) line_text(s + 5, J.pc); else strcat(s, "000");
		field(7, 358, 36, 26, s, C_DIM, false);
		other_bases(s); field(9, 14, 50, 84, s, C_HI, false);
	}
	*s = 0; if (J.prgm && J.pc) prog_name(s, J.prog[J.pc]);
	field(8, 366, 82, 25, s, C_FG, false);
	if (what == SHOW_RUNNING) strcpy(s, "   running"); else if (J.peek == PEEK_SHOW) strcpy(s, J.peeked); else calc16_display(s);
	big(s);
}

void calc_refresh(int what)
{
	char s[90], *o; int i, page;
	if (m16) { refresh16(what); return; }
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
	for (i = 0; i < 40; i++) face_key(i, false);
	text(FX + 3, FY - 12, m16 ? "\x18 = SHIFT  L SL  Q SR  O OR  Y AND  X XOR  T NOT  K #B  S WSIZE  U UNSGN  W LBL  \x18\x1b \x18\x1a < >" : "\x18 = SHIFT  \x18 A-E  L LN  G LOG  Q x\xfd  P \xe3  M MATRIX  H HYP  F FIX  K SOLVE  Z \13  W LBL  U USER", C_DIM, C_BG);
}
