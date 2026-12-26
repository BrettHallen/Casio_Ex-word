/* main.c - RPN15 as a big program (see ../../big): the calculator itself, the menu with the programs on the card, and the memory that lasts */
#include "ex.h"
#include <string.h>
#include "../../keymap/keymap.h"

static const struct big_env *E;
void _exit(int code) { E->exit(code); for (;;) ; }

/* ---------- continuous memory: \RPN15\STATE.DAT for the 15C, STATE16.DAT for the 16C ---------- */
struct program { char name[MAXNAME + 1]; bool edited; };                /* the program in memory: its file, and changed since */
static struct program now, other;                       /* of the calculator that is on, and of the other one */
static char other_doc[DOCMAX];                          /* and the other one's prog_doc */
struct head { char magic[8]; u32 size, sum; };
static struct state { struct head h; struct calc c; char name[MAXNAME + 1]; bool edited; char doc[DOCMAX]; } state;
static struct state16 { struct head h; struct calc16 c; struct program p; bool on; char doc[DOCMAX]; } state16;         /* on: the 16C was the one in use */
static u32 sum_of(const void *p, int n) { const u8 *b = p; u32 s = 0x15c; while (n--) s = (s << 5 | s >> 27) ^ *b++; return s; }
static void sign(struct head *h, const char *magic, int size)
{
	memcpy(h->magic, magic, 8);
	h->size = (u32)size;
	h->sum = sum_of(h + 1, size - (int)sizeof *h);
}
static void fill_state(void)
{
	const struct program *p = m16 ? &other : &now, *q = m16 ? &now : &other;
	memset(&state, 0, sizeof state); memset(&state16, 0, sizeof state16);
	state.c = C; memcpy(state.name, p->name, sizeof p->name); state.edited = p->edited; memcpy(state.doc, m16 ? other_doc : prog_doc, DOCMAX);
	sign(&state.h, "RPN15-1", sizeof state);
	state16.c = J; state16.c.peek = 0; memset(state16.c.peeked, 0, sizeof J.peeked);
	state16.p = *q; state16.on = m16; memcpy(state16.doc, m16 ? prog_doc : other_doc, DOCMAX);
	sign(&state16.h, "RPN16-1", sizeof state16);
}
static bool read_state(const char *name, struct head *to, const char *magic, int size)
{
	if (card_read(name) != size) return false;
	memcpy(to, card_buf, (size_t)size);
	return !memcmp(to->magic, magic, 8) && to->size == (u32)size && to->sum == sum_of(to + 1, size - (int)sizeof *to);
}
static void switch_over(void)
{
	static char t[DOCMAX]; struct program p = now;
	now = other; other = p;
	memcpy(t, prog_doc, DOCMAX); memcpy(prog_doc, other_doc, DOCMAX); memcpy(other_doc, t, DOCMAX);
	m16 = !m16;
}
static u32 saved, saved16;
static void load_state(void)
{
	bool a = read_state("STATE.DAT", &state.h, "RPN15-1", sizeof state), b = read_state("STATE16.DAT", &state16.h, "RPN16-1", sizeof state16);
	if (a) { C = state.c; memcpy(now.name, state.name, sizeof now.name); now.edited = state.edited; memcpy(prog_doc, state.doc, DOCMAX); }
	if (b) { J = state16.c; other = state16.p; memcpy(other_doc, state16.doc, DOCMAX); }
	C.run = false; C.seqn = 0;
	J.run = J.stopping = false; calc16_cancel();
	if (b && state16.on) switch_over();
	fill_state();
	if (a) saved = state.h.sum;
	saved16 = state16.h.sum;                        /* no file is needed until the 16C has been used */
}
static int save_state(void)                             /* only what has changed */
{
	int e = 0, f = 0;
	fill_state();
	/* after an error too, don't try again until there is something new */
	if (state.h.sum != saved) { e = card_write("STATE.DAT", &state, sizeof state); saved = state.h.sum; }
	if (state16.h.sum != saved16) { f = card_write("STATE16.DAT", &state16, sizeof state16); saved16 = state16.h.sum; }
	return e ? e : f;
}
static int lines(void) { return m16 ? J.lines : C.lines; }

/* ---------- menus ---------- */
static const char *foot;                                /* the line at the bottom: a tap on "Back = ..." is the Back key */
static int foot_key(int x)
{
	const char *e = strstr(foot, "ENTER"), *b = strstr(foot, "Back"); int c = (x - 6) / 6 + 1;
	bool in_e = e && c >= e - foot, in_b = b && c >= b - foot;
	return in_e && (!in_b || e > b) ? K_ENTER : in_b ? K_BACK : -1;
}
static int wait_event(void)
{
	for (;;) {
		int e = in_event();
		if (e >= EV_TAP && foot && strstr(foot, "Back") && (e - EV_TAP) >> 10 >= 298) e = foot_key(e & 1023);
		if (e >= 0) return e;
	}
}
#define TAPPED(e) ((e) >= EV_TAP)
#define TAP_X(e)  ((e) & 1023)
#define TAP_Y(e)  (((e) - EV_TAP) >> 10)
static void header(const char *s, const char *keys)
{
	fill(0, 0, 528, 320, C_BG);
	fill(0, 0, 528, 16, C_SEL);
	text(6, 2, s, C_TITLE, C_SEL);
	text(6, 306, keys, C_DIM, C_BG); foot = keys;
	pad_show(PAD_MENU);
}
static bool ask(const char *l1, const char *l2)         /* ENTER = yes */
{
	int k;
	fill(60, 110, 408, 74, C_DIM); fill(62, 112, 404, 70, C_BG);
	text(74, 122, l1, C_FG, C_BG); text(74, 138, l2, C_FG, C_BG); text(74, 160, "ENTER = yes     Back = no", C_HI, C_BG);
	do {                                            /* or a tap on one of the two */
		k = wait_event();
		if (TAPPED(k)) k = TAP_Y(k) < 150 || TAP_Y(k) >= 184 || TAP_X(k) < 60 || TAP_X(k) >= 468 ? -1 : TAP_X(k) < 158 ? K_ENTER : K_BACK;
		else k &= 255;
	} while (k != K_ENTER && k != K_BACK);
	return k == K_ENTER;
}
static void say(const char *l1, const char *l2)
{
	fill(60, 110, 408, 74, C_DIM); fill(62, 112, 404, 70, C_BG);
	text(74, 122, l1, C_ERR, C_BG); text(74, 138, l2, C_FG, C_BG); text(74, 160, "any key", C_HI, C_BG);
	wait_event();
}
static const char *card_error(int e)
{
	return e == CARD_MISSING ? "No card, or no RPN15 folder on it." : e == CARD_FULL ? "The card is full." : "The card did not keep what was written.";
}
/* title, description and labels, with the lines broken at spaces */
#define ROWS 20
static void about(void)
{
	int any = lines(); static char row[400][88]; static char kinds[400], t[2000]; int n = 0, from = 0, top = 0, i, k; char kind;
	while (n < 399 && (from = prog_text(from, &kind, t, sizeof t))) {
		char *p = t; bool first = true;
		if (kind == 'D' && !*t) { if (n && row[n - 1][0]) { row[n][0] = 0; kinds[n++] = 'D'; } continue; }
		while (*p && n < 399) {
			int room = kind == 'D' || kind == 'T' ? 85 : 76, len = (int)strlen(p), at = 0;
			if (len > room) { len = room; while (len > 20 && p[len] != ' ') len--; if (len == 20) len = room; }
			if (kind != 'D' && kind != 'T') {
				if (first) { const char *w = kind == 'L' ? "Label " : kind == 'R' ? "Reg.  " : "Flag  "; memcpy(row[n], w, 6); } else memset(row[n], ' ', 6);
				at = 6;
			}
			memcpy(row[n] + at, p, (size_t)len); row[n][at + len] = 0; kinds[n++] = kind;
			p += len; while (*p == ' ') p++;
			first = false;
		}
	}
	if (!n) { strcpy(row[0], any ? "This program has no description." : "There is no program in memory."); kinds[0] = 'D'; n = 1; }
	header(now.name[0] ? now.name : "Program in memory", n <= ROWS ? "ENTER, Back or a tap = go on" : "Up, down, page keys, tap top or bottom half = move     ENTER or Back = go on");
	for (;;) {
		for (i = 0; i < ROWS; i++) {
			bool in = top + i < n; char c = in ? kinds[top + i] : 'D';
			text_in(6, 24 + i * 14, 86, in ? row[top + i] : "", c == 'T' ? C_TITLE : c == 'L' ? C_HI : c == 'D' ? C_FG : C_DIM, C_BG);
		}
		k = wait_event();
		if (TAPPED(k)) k = n <= ROWS ? K_ENTER : TAP_Y(k) < 160 ? K_PGUP : K_PGDN;      /* top half, bottom half */
		k &= 255;
		if (k == K_DOWN) top++; else if (k == K_UP) top--; else if (k == K_PGDN) top += ROWS - 2; else if (k == K_PGUP) top -= ROWS - 2;
		else if (k == K_ENTER || k == K_BACK) return;
		if (top > n - ROWS) top = n - ROWS;
		if (top < 0) top = 0;
	}
}
static bool load(const char *name)
{
	int n = card_read(name), r; char m[60];
	if (n < 0) { say("Can't read this file.", name); return false; }
	r = prog_import(card_buf, n);
	if (r) {
		char *o = m; int v = r, d = 1;
		if (r < 0) { say(m16 ? "There is no 16C program in this file." : "There is no 15C program in this file.", name); return false; }
		strcpy(m, "Can't read text line "); o += strlen(m);
		while (v / d > 9) d *= 10;
		for (; d; d /= 10) *o++ = (char)('0' + v / d % 10);
		*o++ = '.'; *o = 0;
		say(m, "The program in memory has not changed.");
		return false;
	}
	strcpy(now.name, name); now.edited = false;
	if (m16) { J.prgm = false; calc16_cancel(); } else { C.prgm = false; C.seqn = 0; }
	return true;
}
static bool save_as(void)
{
	char name[MAXNAME + 1]; int n, k, e, len; static const char digits[] = "1234567890", top[] = "QWERTYUIOP";
	if (!lines()) { say("There is no program in memory.", ""); return false; }
	strcpy(name, now.name); n = (int)strlen(name);
	if (n > 4) n -= 4;
	name[n] = 0;
	header("Save the program", "Letters, SHIFT + Q to P = digits, - = SHIFT + A     ENTER = save     Back = don't");
	for (;;) {
		char s[60]; strcpy(s, name); strcat(s, "_"); strcat(s, m16 ? ".16c" : ".15c");
		text(6, 40, "Name:", C_FG, C_BG); text_in(42, 40, 60, s, C_HI, C_BG);
		k = wait_event();
		if (TAPPED(k)) continue;
		if ((k & 255) == K_BACK) return false;
		if ((k & 255) == K_ENTER) { if (n) break; continue; }
		if ((k & 255) == K_DEL) { if (n) name[--n] = 0; continue; }
		if (n >= 24) continue;
		if (k < 26) name[n++] = (char)('A' + k);
		else if (k >= EV_SHIFT && k < EV_SHIFT + 26) { const char *p = strchr(top, 'A' + (k & 255)); if (p) name[n++] = digits[p - top]; else if ((k & 255) == 0) name[n++] = '-'; }
		else if (k == K_SPACE) name[n++] = ' ';
		name[n] = 0;
	}
	strcat(name, m16 ? ".16c" : ".15c");
	if (card_has(name) && !ask("This file is on the card already. Replace it?", name)) return false;
	len = prog_export((char *)card_buf, sizeof card_buf);
	e = card_write(name, card_buf, len);
	if (e) { say("Not saved.", card_error(e)); return false; }
	strcpy(now.name, name); now.edited = false;
	return true;
}
static void help(void)
{
	static const char *const h[] = {
		"All 40 keys are on the touch pad. The ones drawn on the main screen can be tapped too.",
		"", "Other EX-word keys", "  Up / down        R\x18 / R\x19                  Page up / down   BST / SST",
		"  Left or right    x\6y                      Del              \x1b   SHIFT + Del = CLx",
		"  Back             stops a program, cancels half an instruction, or opens the menu",
		"  f, g or SHIFT    a second press cancels it",
		"  Speaker key      menu                     SHIFT + ENTER    LSTx",
		"  SHIFT + W LBL    SHIFT + F FIX            SHIFT + K SOLVE  SHIFT + Z \13",
		"  SHIFT + H HYP    SHIFT + U USER           SHIFT + A to E   labels: f A to f E",
		"", "Using a program", "  Choose it in the menu. Its description says what to do. SHIFT + A starts label A.",
		"  Any key stops it, and R/S (K) goes on.",
		"", "Writing one", "  g P/R (G K) switches to program mode and back. New lines go after the one shown.",
		"  \x1b deletes that line. SST and BST move. GTO CHS 012 goes to line 12.",
		"  f CLR PRGM deletes the whole program.",
		"  Save in the menu makes a .15c file, which HP-15C simulators on a PC can read too.", 0 };
	static const char *const h16[] = {
		"All 40 keys are on the touch pad. The ones drawn on the main screen can be tapped too.",
		"Other EX-word keys",
		"  SHIFT + A to F    digits A to F            SHIFT + \033 / \032       < and > (scroll)",
		"  Up / down         R\030 / R\031                  Page up / down      BST / SST",
		"  Left or right     x\006y                      Speaker key         menu",
		"  SHIFT + Del       CLx                      SHIFT + ENTER       LSTx",
		"  SHIFT + L, Q, H   SL, SR, ASR              SHIFT + O, Y, X, T  OR, AND, XOR, NOT",
		"  SHIFT + R, V, P   \373x, 1/x, ABS             SHIFT + K, Z, G     #B, MASKR, STATUS",
		"  SHIFT + S, U, W   WSIZE, UNSGN, LBL        SHIFT + I, J        I, (i)",
		"  Back              stops a program, cancels half an instruction, or opens the menu",
		"  f, g or SHIFT     a second press cancels it",
		"",
		"Numbers",
		"  8 f WSIZE sets words of 8 bits, 0 f WSIZE 64. The top line shows the size, C and G.",
		"  f WINDOW 1 shows the next 8 digits of a long number. Above it X is in other bases.",
		"  f FLOAT 4 changes to decimal numbers with 4 places; HEX, DEC, OCT or BIN goes back.",
		"",
		"Programs",
		"  g P/R (G K) switches to program mode and back. GTO . 012 goes to line 12.",
		"  Save in the menu makes a .16c file, which HP-16C simulators on a PC can read too.",
		0 };
	const char *const *l = m16 ? h16 : h; int i;
	header(m16 ? "RPN15 as a 16C: help" : "RPN15: help", "any key or a tap = go back     T = test the main touch screen");
	for (i = 0; l[i]; i++) text(6, 24 + i * 14, l[i], l[i][0] == ' ' ? C_FG : C_TITLE, C_BG);
	if ((wait_event() & 0x1fff) != 19) return;      /* the letter T */
	header("RPN15: test of the main touch screen", "");
	in_touch_test();
	wait_event();
}
static bool menu(void)                                  /* false: leave RPN15 */
{
	static char names[200][MAXNAME + 1]; enum { ABOUT, SAVE, SWITCH, HELP, LEAVE, FIRST, SEEN = 19 };     /* the lines, and from FIRST on the files */
	const char *const first[] = { "About the program in memory", "Save the program in memory", m16 ? "Change to the 15C (scientific)" : "Change to the 16C (bits and bytes)", "Help", "Leave RPN15" };
	int n = card_list(names, 200), at = n ? FIRST : ABOUT, top = 0, i, k; bool draw = true;
	for (i = 0; i < n; i++) if (!strcmp(names[i], now.name)) at = FIRST + i;
	for (;;) {
		if (draw) header(m16 ? "RPN15 as a 16C: programs on the card, in \\RPN15\\" : "RPN15 as a 15C: programs on the card, in \\RPN15\\", "Up, down or a tap = move     ENTER or tap again = choose     Back = calculator");
		draw = false;
		if (at < 0) at = 0;
		if (at > n + FIRST - 1) at = n + FIRST - 1;
		if (at < FIRST) top = 0; else if (at - top >= SEEN) top = at - SEEN + 1; else if (at < top) top = at;
		for (i = 0; i < SEEN; i++) {
			int j = top + i; const char *s = j < FIRST ? first[j] : j < n + FIRST ? names[j - FIRST] : j > FIRST || n ? "" :
				m16 ? "(no .16c files. Put them in the RPN15 folder of the card)" : "(no .15c files. Put them in the RPN15 folder of the card)";
			text_in(12, 26 + i * 14, 84, s, j == at ? C_BG : j < FIRST ? C_HI : C_FG, j == at ? C_HI : C_BG);
		}
		k = wait_event();
		if (TAPPED(k)) {
			i = TAP_Y(k) < 26 ? SEEN : (TAP_Y(k) - 26) / 14;
			if (i >= SEEN || top + i > n + FIRST - 1) continue;
			if (top + i != at) { at = top + i; continue; }
			k = K_ENTER;
		}
		k &= 0x1fff;
		if (k == K_UP) at--; else if (k == K_DOWN) at++; else if (k == K_PGUP) at -= SEEN - 1; else if (k == K_PGDN) at += SEEN - 1;
		else if (k == K_BACK || k == K_AUDIO) return true;
		else if (k < 26) {                      /* a letter: the next name that starts with it */
			for (i = 1; i <= n; i++) { int j = (at - FIRST + i + n) % n; if (at < FIRST) j = i - 1; if ((names[j][0] & ~32) == 'A' + k) { at = FIRST + j; break; } }
		} else if (k == K_ENTER) {
			draw = true;
			if (at == ABOUT) about();
			else if (at == SAVE) { if (save_as()) return true; }
			else if (at == SWITCH) { switch_over(); return true; }
			else if (at == HELP) help();
			else if (at == LEAVE) return false;
			else if (!(now.edited && lines()) || ask("The program in memory has not been saved. Replace it?", now.name)) if (load(names[at - FIRST])) { about(); return true; }
		}
	}
}

/* ---------- the calculator ---------- */
/* what the EX-word's keys do on the 15C: one key, or f or g (42, 43) and a key */
static const u8 plain[26] = { K_CHS, K_DOT, K_SUB, K_RCL, 3, K_F, K_G, K_GTO, 8, K_GSB, K_RS, K_SST, K_SIGMA, K_EEX, 9, 0, 1, 4, K_STO, 5, 7, K_ADD, 2, K_MUL, 6, K_DIV };
static const u8 shifted[26][2] = { { K_F, 11 }, { K_F, 12 }, { K_F, 13 }, { K_F, 14 }, { K_F, 15 }, { K_F, 7 }, { K_G, 13 }, { K_F, K_GTO }, { K_F, K_TAN }, { K_F, K_COS },
	{ K_F, K_DIV }, { K_G, 12 }, { K_F, K_CHS }, { K_EXP }, { K_COS }, { K_G, K_EEX }, { K_G, K_SQRT }, { K_SQRT }, { K_SIN }, { K_TAN }, { K_F, K_RCL }, { K_INV }, { K_F, K_SST },
	{ K_POW }, { K_POW10 }, { K_F, K_MUL } };
/* the same for the 16C. SHIFT + A to F are the digits A to F */
static const u8 plain16[26] = { J_CHS, J_DOT, J_SUB, J_RCL, 3, J_F, J_G, J_GTO, 8, J_GSB, J_RS, J_SST, J_HEX, J_DEC, 9, 0, 1, 4, J_STO, 5, 7, J_ADD, 2, J_MUL, 6, J_DIV };
static const u8 shifted16[26][2] = { { 11 }, { 12 }, { 13 }, { 14 }, { 15 }, { 16 }, { J_F, J_DOT }, { J_G, 12 }, { J_F, J_SST }, { J_F, J_RS }, { J_G, 7 }, { J_F, 11 }, { J_OCT },
	{ J_BIN }, { J_F, J_ADD }, { J_G, 8 }, { J_F, 12 }, { J_G, J_OCT }, { J_F, J_STO }, { J_F, J_SUB }, { J_F, 3 }, { J_G, J_BIN }, { J_G, J_GTO }, { J_F, J_DIV }, { J_F, J_MUL }, { J_F, 8 } };
static int press(int k)
{
	int before = lines(), r = m16 ? calc16_press(k) : calc_press(k);
	if (lines() != before) now.edited = true;
	return r;
}
/* with USER on, the top row's five keys and their f functions change places. A key that says √x should still mean √x */
static int press2(int a, int b)
{
	if (m16) {
		if (!b || J.err != NO_ERR) return press(a);
		J.shift = 0;
		press(a);
		return press(b);
	}
	if (C.err != NO_ERR) return press(a);           /* the key after an error only clears it */
	if (C.user && !C.seqn && a == K_F && b >= 11 && b <= 15) return press(b);
	if (C.user && !C.seqn && !b && a >= 11 && a <= 15) { press(K_F); return press(a); }
	if (!b) return press(a);
	if (C.seqn == 1 && (C.seq[0] == K_F || C.seq[0] == K_G)) C.seqn = 0;
	press(a);
	return press(b);
}
static bool running(void) { return m16 ? J.run : C.run; }
static int step(void) { return m16 ? calc16_step() : calc_step(); }
static void stop(void) { if (m16) calc16_stop(); else calc_stop(); }
static bool half(void) { return m16 ? J.pend || J.shift : C.seqn != 0; }                /* half an instruction */
static void cancel(void) { if (m16) calc16_cancel(); else C.seqn = 0; }
static bool calculator(void)                            /* false: leave */
{
	int k, r, show = SHOW_X, was_shift = 0; bool dirty = true, blink = false; u32 changed = 0, t, next = 0; bool unsaved = false;
	calc_screen();
	for (;;) {
		if (running()) {                        /* a program */
			int s = STEP_MORE; u32 from = ex_now(); bool shown = false;
			while (s == STEP_MORE) {
				s = step();
				if (!shown && (int)(ex_now() - from) > 12) { calc_refresh(SHOW_RUNNING); shown = true; }
				if (in_event() >= 0) { stop(); if (!running()) break; }
			}
			show = SHOW_X;
			calc_refresh(SHOW_X);
			if (s == STEP_PAUSE && running()) {
				for (from = ex_now(); running() && ex_now() - from < 128; ) if (in_event() >= 0) { stop(); break; }
			}
			dirty = true; unsaved = true; changed = ex_now();
			continue;
		}
		if (dirty) { calc_refresh(show); dirty = false; }
		k = in_event();
		if (in_shift() != was_shift) { was_shift = in_shift(); dirty = true; }
		t = ex_now();
		if (k < 0) {
			if (!m16 && C.flag[9] && !C.prgm && C.err == NO_ERR && show == SHOW_X && (int)(t - next) >= 0) { blink = !blink; next = t + 48; calc_refresh(blink ? SHOW_BLANK : SHOW_X); }
			if (unsaved && t - changed > 15 * 128 && !half()) { save_state(); unsaved = false; }           /* in case the power goes */
			continue;
		}
		dirty = true; unsaved = true; changed = t; blink = false;
		if (show != SHOW_X) show = SHOW_X;
		r = PRESS_OK;
		if (k >= EV_PAD) {
			int c = face_code(k - EV_PAD);
			r = c == K_ON ? PRESS_ON : press(c);
		} else switch (k) {
		case K_ENTER: r = press(K_ENT); break;
		case K_ENTER + EV_SHIFT: r = press2(K_G, K_ENT); break;
		case K_DEL: r = press(K_BSP); break;
		case K_DEL + EV_SHIFT: r = press2(K_G, K_BSP); break;
		case K_UP: r = press2(K_G, K_RDN); break;
		case K_DOWN: r = press(K_RDN); break;
		case K_LEFT: case K_RIGHT: r = press(K_XY); break;
		case K_LEFT + EV_SHIFT: case K_RIGHT + EV_SHIFT: if (m16) r = press2(K_G, k == K_LEFT + EV_SHIFT ? K_STO : K_RCL); break;
		case K_PGUP: r = press2(K_G, m16 ? J_SST : K_SST); break;
		case K_PGDN: r = press(m16 ? J_SST : K_SST); break;
		case K_AUDIO: r = PRESS_ON; break;
		case K_BACK: if (half()) cancel(); else if (m16 && J.peek) J.peek = PEEK_NONE; else if (m16 ? J.err != NO_ERR : C.err != NO_ERR) press(K_BSP); else r = PRESS_ON; break;
		default:
			if (k < 26) r = press2(m16 ? plain16[k] : plain[k], 0);
			else if (k >= EV_SHIFT && k < EV_SHIFT + 26) { const u8 *c = (m16 ? shifted16 : shifted)[k - EV_SHIFT]; r = press2(c[0], c[1]); }
		}
		if (r == PRESS_ON) {
			cancel(); C.in.on = J.in.on = false; J.peek = 0;
			if (!menu()) return false;
			calc_screen();
		}
		if (r == PRESS_MEM) show = SHOW_MEM;
		if (r == PRESS_IMAGINARY) show = SHOW_IMAGINARY;
		if (r == PRESS_MANTISSA) show = SHOW_MANTISSA;
	}
}
int big_main(const struct big_env *env)
{
	int e;
	E = env;
	if (!in_open()) return 1;
	calc_reset(); calc16_reset();
	load_state();
	calculator();
	if ((e = save_state())) say("The calculator's memory was not saved.", card_error(e));
	in_close();
	return 0;
}
