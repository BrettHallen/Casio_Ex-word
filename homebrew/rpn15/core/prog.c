/* prog.c - see prog.h */
#include "prog.h"
#include <string.h>

char prog_doc[DOCMAX];
bool m16;

/* ---- names ---- */
static const char *const plain[50] = {
	"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "\xf6", "\xfbx", "e\7", "10\7", "y\7", "1/x", "CHS", 0, 0, 0,
	"\5", "SST", "GTO ", "SIN", "COS", "TAN", "EEX", 0, 0, 0, "-", "R/S", "GSB ", "R\x19", "x\6y", "BSP", "ENTER", 0, 0, 0,
	"+", 0, 0, 0, "STO ", "RCL ", 0, 0, ".", "\xe4+",
};
static const char *const f_name[50] = {
	"x!", "\x1aR", "\x1aH.MS", "\x1aRAD", "x\6 ", "DSE ", "ISG ", "FIX ", "SCI ", "ENG ", "SOLVE ", 0, 0, 0, 0, 0, "MATRIX ", 0, 0, 0,
	"\13 ", "LBL ", "", "DIM ", 0, "I", "RESULT ", 0, 0, 0, "Re\6Im", "PSE", "CLEAR \xe4", 0, "CLEAR REG", 0, "RAN#", 0, 0, 0,
	"Py,x", 0, 0, 0, "FRAC", 0, 0, 0, "\3,r", "L.R.",
};
static const char *const g_name[50] = {
	"\2", "\x1aP", "\x1aH", "\x1a" "DEG", "SF ", "CF ", "F? ", "DEG", "RAD", "GRD", "x\xf3y", "x\xfd", "LN", "LOG", "%", "\10%", "ABS", 0, 0, 0,
	"x=0", 0, "", "SIN\4", "COS\4", "TAN\4", "\xe3", 0, 0, 0, "TEST ", 0, "RTN", "R\x18", "RND", "CLx", "LSTx", 0, 0, 0,
	"Cy,x", 0, 0, 0, "INT", 0, 0, 0, "s", "\xe4-",
};
static const char *const tests[10] = { "x\1" "0", "x>0", "x<0", "x\xf2" "0", "x\xf3" "0", "x=y", "x\1y", "x>y", "x<y", "x\xf2y" };
static char *add(char *o, const char *s) { while (s && *s) *o++ = *s++; *o = 0; return o; }
static char *operand(char *o, int k)
{
	if (k <= 9) *o++ = (char)('0' + k);
	else if (k >= 50) { *o++ = '.'; *o++ = (char)('0' + k - 50); }
	else if (k >= 11 && k <= 15) *o++ = (char)('A' + k - 11);
	else return add(o, k == K_TAN ? "I" : "(i)");
	*o = 0;
	return o;
}
/* the 16C's */
static const char *const plain16[50] = {
	"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "\xf6", "A", "B", "C", "D", "E", "F", 0, 0, 0,
	"\5", "GSB ", "GTO ", "HEX", "DEC", "OCT", "BIN", 0, 0, 0, "-", "R/S", "SST", "R\x19", "x\6y", "BSP", "ENTER", 0, 0, 0,
	"+", 0, 0, 0, "STO ", "RCL ", 0, 0, ".", "CHS",
};
static const char *const f_name16[50] = {
	0, "1's", "2's", "UNSGN", "SB", "CB", "B?", "MASKL", "MASKR", "RMD", "XOR", "SL", "SR", "RL", "RR", "RLn", "RRn", 0, 0, 0,
	"AND", "x\6(i)", "x\6I", "SHOW HEX", "SHOW DEC", "SHOW OCT", "SHOW BIN", 0, 0, 0, "NOT", 0, 0, 0, "CLEAR REG", 0, "WINDOW ", 0, 0, 0,
	"OR", 0, 0, 0, "WSIZE", "FLOAT ", 0, 0, 0, "EEX",
};
static const char *const g_name16[50] = {
	"x\1y", "x\xf3y", "x<0", "x>y", "SF ", "CF ", "F? ", "#B", "ABS", "DBLR", "DBL\xf6", "LJ", "ASR", "RLC", "RRC", "RLCn", "RRCn", 0, 0, 0,
	"DBL\5", "RTN", "LBL ", "DSZ", "ISZ", "\xfbx", "1/x", 0, 0, 0, "x>0", 0, 0, "R\x18", "PSE", "CLx", "LSTx", 0, 0, 0,
	"x=0", 0, 0, 0, "<", ">", 0, 0, "x\1" "0", "x=y",
};
static void name16(char *o, ins i)
{
	int a = (int)(i & 255), b = (int)(i >> 8 & 255), c = (int)(i >> 16 & 255), k = c != 255 ? c : b;
	o = add(o, a == K_F ? f_name16[b] : a == K_G ? g_name16[b] : plain16[a]);
	if (k == 255 || ((a == K_F || a == K_G) && c == 255)) return;
	if (k >= 50) { *o++ = '.'; k = k < 60 ? k - 50 : k - 60 + 11; }
	add(o, k == J_SST ? "I" : k == J_RS ? "(i)" : plain16[k]);
}
void prog_name(char *o, ins i)
{
	int a = (int)(i & 255), b = (int)(i >> 8 & 255), c = (int)(i >> 16 & 255);
	if (m16) { name16(o, i); return; }
	if (a == K_F || a == K_G) {
		if (a == K_G && b == K_SUB) { add(o, tests[c]); return; }
		if (b == K_GTO) { o = add(o, plain[c]); o = add(o, "H"); if (a == K_G) add(o, "\4"); return; }
		o = add(o, (a == K_F ? f_name : g_name)[b]);
		if (c != 255) operand(o, c);
		return;
	}
	o = add(o, plain[a]);
	if (b == 255) return;
	if (a == K_STO || a == K_RCL) {
		const char *s = b == K_CHS ? "MATRIX " : b == K_G ? "g " : b == K_EEX ? "RESULT" : b == K_ENT ? "RAN#" : b == K_SIN ? "DIM " : b == K_SIGMA ? "\xe4+" :
			b == K_DIV || b == K_MUL || b == K_SUB || b == K_ADD ? plain[b] : 0;
		if (s) { o = add(o, s); if (c != 255) { if (b == K_ADD || b == K_SUB || b == K_MUL || b == K_DIV) *o++ = ' '; operand(o, c); } return; }
	}
	o = operand(o, b);
	if (i & USER_BIT) add(o, " u");
}

/* ---- characters ---- */
static const struct { uint16_t u; uint8_t g; } glyphs[] = {
	{ 0x2260, G_NE }, { 0x207b, G_INVERSE }, { 0xd7, G_TIMES }, { 0x2277, G_SWAP }, { 0x2194, G_SWAP }, { 0x2c3, G_POWX }, { 0x221a, 0xfb }, { 0x3c0, 0xe3 }, { 0x3a3, 0xe4 },
	{ 0x2211, 0xe4 }, { 0xf7, 0xf6 }, { 0xb2, 0xfd }, { 0x2264, 0xf3 }, { 0x2265, 0xf2 }, { 0x222b, G_INTEG }, { 0x2192, 0x1a }, { 0x2190, 0x1b }, { 0x2191, 0x18 },
	{ 0x2193, 0x19 }, { 0x2212, '-' }, { 0x2013, '-' }, { 0x2014, '-' }, { 0x2018, '\'' }, { 0x2019, '\'' }, { 0x201c, '"' }, { 0x201d, '"' }, { 0xb0, 0xf8 },
	{ 0xb7, 0xfa }, { 0x2022, 0xfa }, { 0xb1, 0xf1 }, { 0xa0, ' ' }, { 0x3b1, 0xe0 }, { 0x3b2, 0xe1 }, { 0xdf, 0xe1 }, { 0xb5, 0xe6 }, { 0x3bc, 0xe6 }, { 0x3b8, 0xe9 }, { 0x3b4, 0xeb },
	{ 0x3b5, 0xee }, { 0x221e, 0xec }, { 0xbd, 0xab }, { 0xbc, 0xac }, { 0xe4, 0x84 }, { 0xf6, 0x94 }, { 0xfc, 0x81 }, { 0xc4, 0x8e }, { 0xd6, 0x99 }, { 0xdc, 0x9a },
	{ 0xe9, 0x82 }, { 0xe8, 0x8a }, { 0x394, G_DELTA }, { 0x2206, G_DELTA },
};
int to_glyph(int u)                                     /* 0: leave it out */
{
	unsigned i;
	if (u == '\t') return ' ';
	if (u < 127) return u >= 32 ? u : 0;
	for (i = 0; i < sizeof glyphs / sizeof *glyphs; i++) if (glyphs[i].u == u) return glyphs[i].g;
	return u == 0xb9 || (u >= 0x300 && u < 0x370) || u == 0xfeff ? 0 : '?';
}
int utf8_next(const char **p)
{
	const uint8_t *s = (const uint8_t *)*p; int c = *s++, n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
	if (n) { c &= 0x3f >> n; while (n-- && (*s & 0xc0) == 0x80) c = c << 6 | (*s++ & 0x3f); }
	*p = (const char *)s;
	return c;
}
static char *put_utf8(char *o, int c)
{
	if (c < 0x80) *o++ = (char)c;
	else if (c < 0x800) { *o++ = (char)(0xc0 | c >> 6); *o++ = (char)(0x80 | (c & 63)); }
	else { *o++ = (char)(0xe0 | c >> 12); *o++ = (char)(0x80 | (c >> 6 & 63)); *o++ = (char)(0x80 | (c & 63)); }
	return o;
}

/* ---- reading ---- */
struct source { const uint8_t *p, *end; int wide; };    /* wide: 0 UTF-8, 1 UTF-16 little-endian, 2 big-endian */
static int next_char(struct source *s)                  /* a UTF-8 byte or a UTF-16 unit; -1 at the end */
{
	int c;
	if (s->end - s->p < (s->wide ? 2 : 1)) return -1;
	if (!s->wide) return *s->p++;
	c = s->wide == 1 ? s->p[0] | s->p[1] << 8 : s->p[1] | s->p[0] << 8;
	s->p += 2;
	return c;
}
static bool is_digit(int c) { return c >= '0' && c <= '9'; }
static bool space(int c) { return c == ' ' || c == '\t' || c == ','; }
/* adds a key code to an instruction; as calc_key, for either calculator */
static int add_code(uint8_t *k, int *n, int v)
{
	if (!m16) return calc_key(k, n, v);
	if (*n == 2 && k[1] == J_DOT && (v < 10 || (v >= 11 && v <= 16))) k[1] = (uint8_t)(v < 10 ? 50 + v : 60 + v - 11);          /* .F */
	else if (*n < 3) k[(*n)++] = (uint8_t)v;
	else return SEQ_BAD;
	return calc16_seq(k, *n);
}
static int letter(int c) { return !m16 ? 0 : c >= 'A' && c <= 'F' ? c - 'A' + 11 : c >= 'a' && c <= 'f' ? c - 'a' + 11 : 0; }
static bool code_char(int c) { return is_digit(c) || letter(c); }
/* key codes such as "42 21 11", "42,21,11", "44 .0", "u 44 11" or "44 11 u", up to `end`. false: something else is there */
static bool codes(const char *p, const char *end, ins *to)
{
	uint8_t k[4]; int n = 0, r = SEQ_BAD, v; bool user = false;
	while (p < end) {
		if (space(*p)) {
			/* ",0" is ".0" in a country with decimal commas; "42,21" is only a list */
			if (*p == ',' && p + 1 < end && is_digit(p[1]) && !(p + 2 < end && is_digit(p[2])) && n && r == SEQ_MORE && p[-1] == ' ') { r = add_code(k, &n, K_DOT); if (r == SEQ_BAD) return false; }
			p++;
			continue;
		}
		if (*p == 'u' || *p == 'U') { user = true; p++; continue; }
		if (n && r != SEQ_MORE) return false;
		if (*p == '.') { v = K_DOT; p++; }
		else if ((v = letter(*p))) p++;
		else if (is_digit(*p)) { v = *p++ - '0'; if (p < end && is_digit(*p)) { v = v * 10 + *p++ - '0'; if (v < 10) return false; } if (p < end && is_digit(*p)) return false; }
		else return false;
		r = add_code(k, &n, v);
		if (r == SEQ_BAD) return false;
	}
	if (!n || r != SEQ_KEY) return false;
	*to = calc_pack(k, n);
	if (user && !m16 && calc_user(*to)) *to |= USER_BIT;
	return true;
}
/* one line of text. 1: a step (*to), 0: nothing for us, -1: wrong */
static int step(const char *p, int *number, ins *to)
{
	const char *q, *e; int n = 0, d = 0; bool table = false;
	while (*p == ' ' || *p == '\t' || *p == '|') { table |= *p == '|'; p++; }
	while (is_digit(*p) && d < 4) { n = n * 10 + *p++ - '0'; d++; }
	if (!d || d > 3) return 0;
	*number = n;
	while (*p == ' ' || *p == '\t') p++;
	if (*p == '{') {
		if (!(e = strchr(++p, '}'))) return -1;
		if (!n) return 0;
		return codes(p, e, to) ? 1 : -1;
	}
	if (table && *p == '|') {                       /* the cell that holds nothing but key codes, looking from the right */
		bool found = false; ins i;
		if (!n) return 0;
		for (p++; *p; p = *e ? e + 1 : e) {
			e = strchr(p, '|');
			if (!e) e = p + strlen(p);
			for (q = p; q < e && !code_char(*q); q++) ;
			if (q < e && codes(p, e, &i)) { *to = i; found = true; }
		}
		return found ? 1 : -1;
	}
	if (*p == '-' && d == 3) {                      /* 001-42,21,11 and then perhaps a name */
		p++;
		if (!n) return 0;
		while (*p == ' ') p++;
		for (e = p; code_char(*e) || *e == ',' || *e == '.' || (*e == ' ' && (code_char(e[1]) || e[1] == ' ' || e[1] == '.')); e++) ;
		for (; e > p; e--) if ((e == p || code_char(e[-1])) && !is_digit(*e) && codes(p, e, to)) return 1;
		return -1;
	}
	return 0;
}
int prog_import(const uint8_t *f, int len)
{
	static ins got[MAXLINES + 1]; static char doc[DOCMAX], line[512];
	struct source s = { f, f + len, 0 }; int c, n = 0, row = 0, ndoc = 0, number, lines = 0, r; ins i; bool end = false; int most = m16 ? LINES16 : MAXLINES;
	if (len > 1 && f[0] == 0xff && f[1] == 0xfe) { s.wide = 1; s.p += 2; }
	else if (len > 1 && f[0] == 0xfe && f[1] == 0xff) { s.wide = 2; s.p += 2; }
	else if (len > 2 && f[0] == 0xef && f[1] == 0xbb && f[2] == 0xbf) s.p += 3;
	else if (len > 3 && f[1] == 0 && f[3] == 0) s.wide = 1;
	while (!end) {
		c = next_char(&s);
		if (c == 0) continue;
		if (c >= 0 && c != '\n') { if (c != '\r' && n < (int)sizeof line - 4) { if (s.wide) n = (int)(put_utf8(line + n, c) - line); else line[n++] = (char)c; } continue; }
		end = c < 0;
		line[n] = 0;
		row++;
		if (line[0] == '#' && line[1] && strchr("TDLRF", line[1]) && strchr(line, ':') && ndoc + n + 2 < DOCMAX) {
			memcpy(doc + ndoc, line, (size_t)n); ndoc += n; doc[ndoc++] = '\n';
		} else if (line[0] != '#') {
			r = step(line, &number, &i);
			if (r < 0 || (r && (number != lines + 1 || lines == most))) return row;
			if (r) got[++lines] = i;
		}
		n = 0;
	}
	if (!lines) return -1;
	if (m16) calc16_program(got + 1, lines);
	else { memcpy(C.prog, got, sizeof got); C.lines = (int16_t)lines; calc_goto(0); }
	doc[ndoc] = 0;
	memcpy(prog_doc, doc, sizeof doc);
	return 0;
}

/* ---- writing ---- */
static char *number3(char *o, int n) { *o++ = (char)('0' + n / 100); *o++ = (char)('0' + n / 10 % 10); *o++ = (char)('0' + n % 10); return o; }
int prog_export(char *to, int max)
{
	char *o = to, name[16], *q, cell[16]; int n, k, j, len = (int)strlen(prog_doc), lines = m16 ? J.lines : C.lines; unsigned g;
	const char *head = m16 ? "# HP-16C program, written by RPN15 on a Casio EX-word\n" : "# HP-15C program, written by RPN15 on a Casio EX-word\n";
	if (max < 100 + len + lines * 64) return -1;
	o = add(o, head); o = add(o, prog_doc);
	o = add(o, "\n   000 {             } \n");
	for (n = 1; n <= lines; n++) {
		ins i = m16 ? J.prog[n] : C.prog[n];
		for (q = cell, j = 0; j < 3; j++) {
			k = (int)(i >> (8 * j) & 255);
			if (k == 255) break;
			if (j) *q++ = ' ';
			if (k >= 50) { *q++ = m16 ? '.' : '4'; if (!m16) { *q++ = '8'; *q++ = ' '; } k = k < 60 ? k - 50 : k - 60 + 11; }
			if (m16 && k >= 11 && k <= 16) { if (!j || q[-1] != '.') *q++ = ' '; *q++ = (char)('A' + k - 11); continue; }
			if (j && q[-1] == '.') { *q++ = (char)('0' + k); continue; }
			*q++ = k > 9 ? (char)('0' + k / 10) : ' '; *q++ = (char)('0' + k % 10);
		}
		if (i & USER_BIT) { *q++ = ' '; *q++ = 'u'; }
		*q = 0;
		o = add(o, "   "); o = number3(o, n); o = add(o, " { ");
		for (j = (int)(q - cell); j < 11; j++) *o++ = ' ';
		o = add(o, cell); o = add(o, " } ");
		prog_name(name, i);
		for (q = name; *q; q++) {
			uint8_t ch = (uint8_t)*q;
			if (ch == G_MEAN) o = add(o, "x\xcc\x84");
			else if (ch == G_YHAT) o = add(o, "\xc5\xb7");
			else if (ch == G_INVERSE) o = add(o, "\xe2\x81\xbb\xc2\xb9");
			else if (ch >= 32 && ch < 127) *o++ = (char)ch;
			else for (g = 0; g < sizeof glyphs / sizeof *glyphs; g++) if (glyphs[g].g == ch) { o = put_utf8(o, glyphs[g].u); break; }
		}
		*o++ = '\n';
	}
	*o = 0;
	return (int)(o - to);
}

int prog_text(int from, char *kind, char *to, int max)
{
	const char *p = prog_doc + from, *q; int n = 0, c;
	if (!*p) return 0;
	*kind = p[1];
	p += 2;
	if (*kind == 'L' || *kind == 'R' || *kind == 'F') {              /* the label's or register's own name: -1 is A */
		if (*kind == 'L' && *p == '-' && is_digit(p[1])) { to[n++] = (char)('A' + p[1] - '1'); p += 2; }
		else {
			for (c = 0; is_digit(*p); p++) c = c * 10 + *p - '0';
			if (m16 && *kind == 'L' && c > 9 && c < 16) { to[n++] = (char)('A' + c - 10); c = -1; }
			else if (c > 9 && c < 20 && !m16) to[n++] = '.'; else if (c > 9 && *kind == 'R') { to[n++] = (char)('0' + c / 10); }
			if (c >= 0) to[n++] = (char)('0' + c % 10);
		}
		while (*p && *p != ':' && *p != '\n') { if (n < max - 3) to[n++] = *p; p++; }
		to[n++] = ' ';
	}
	if (*p == ':') p++;
	while (*p && *p != '\n') {
		if (*p == '<' && (is_digit(p[1]) == false) && p[1] != ' ' && p[1] != '=' && (q = strchr(p, '>')) && !memchr(p, '\n', (size_t)(q - p))) { p = q + 1; continue; }
		if (*p == '&') {
			static const char *const ent[] = { "&lt;", "<", "&gt;", ">", "&amp;", "&", "&nbsp;", " ", "&quot;", "\"" }; int e;
			for (e = 0; e < 10; e += 2) if (!strncmp(p, ent[e], strlen(ent[e]))) break;
			if (e < 10) { if (n < max - 1) to[n++] = ent[e + 1][0]; p += strlen(ent[e]); continue; }
		}
		c = to_glyph(utf8_next(&p));
		if (c && n < max - 1) to[n++] = (char)c;
	}
	to[n] = 0;
	return (int)(p - prog_doc) + (*p == '\n');
}
