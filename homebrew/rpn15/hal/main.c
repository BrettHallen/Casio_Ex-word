/* main.c - RPN15 as a big program (see ../../big): the calculator itself, the menu with the programs on the card, and the memory that lasts */
#include "ex.h"
#include <string.h>
#include "../../keymap/keymap.h"

static const struct big_env *E;
void _exit(int code) { E->exit(code); for (;;) ; }

/* ---------- continuous memory: \RPN15\STATE.DAT ---------- */
#define STATE "STATE.DAT"
static struct state { char magic[8]; u32 size, sum; struct calc c; char name[MAXNAME + 1]; bool edited; char doc[DOCMAX]; } state;
static char file_name[MAXNAME + 1]; static bool edited;                 /* the program in memory: its file, and changed since */
static u32 sum_of(const void *p, int n) { const u8 *b = p; u32 s = 0x15c; while (n--) s = (s << 5 | s >> 27) ^ *b++; return s; }
static void fill_state(void)
{
	memset(&state, 0, sizeof state);
	memcpy(state.magic, "RPN15-1", 8);
	state.size = sizeof state;
	state.c = C; memcpy(state.name, file_name, sizeof file_name); state.edited = edited; memcpy(state.doc, prog_doc, DOCMAX);
	state.sum = sum_of(&state.c, (int)(sizeof state - offsetof(struct state, c)));
}
static bool load_state(void)
{
	if (card_read(STATE) != (int)sizeof state) return false;
	memcpy(&state, card_buf, sizeof state);
	if (memcmp(state.magic, "RPN15-1", 8) || state.size != sizeof state || state.sum != sum_of(&state.c, (int)(sizeof state - offsetof(struct state, c)))) return false;
	C = state.c; memcpy(file_name, state.name, sizeof file_name); edited = state.edited; memcpy(prog_doc, state.doc, DOCMAX);
	return true;
}
static u32 saved_sum;
static int save_state(void)                             /* only when something has changed */
{
	int e;
	fill_state();
	if (state.sum == saved_sum) return 0;
	e = card_write(STATE, &state, sizeof state);
	saved_sum = state.sum;                          /* after an error too: don't try again until there is something new */
	return e;
}

/* ---------- menus ---------- */
static int wait_event(void) { int e; while ((e = in_event()) < 0) ; return e; }
static void header(const char *s, const char *keys)
{
	fill(0, 0, 528, 320, C_BG);
	fill(0, 0, 528, 16, C_SEL);
	text(6, 2, s, C_TITLE, C_SEL);
	text(6, 306, keys, C_DIM, C_BG);
	pad_show(PAD_MENU);
}
static bool ask(const char *l1, const char *l2)         /* ENTER = yes */
{
	int k;
	fill(60, 110, 408, 74, C_DIM); fill(62, 112, 404, 70, C_BG);
	text(74, 122, l1, C_FG, C_BG); text(74, 138, l2, C_FG, C_BG); text(74, 160, "ENTER = yes     Back = no", C_HI, C_BG);
	do k = wait_event() & 255; while (k != K_ENTER && k != K_BACK);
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
	static char lines[400][88]; static char kinds[400], t[2000]; int n = 0, from = 0, top = 0, i, k; char kind;
	while (n < 399 && (from = prog_text(from, &kind, t, sizeof t))) {
		char *p = t; bool first = true;
		if (kind == 'D' && !*t) { if (n && lines[n - 1][0]) { lines[n][0] = 0; kinds[n++] = 'D'; } continue; }
		while (*p && n < 399) {
			int room = kind == 'D' || kind == 'T' ? 85 : 76, len = (int)strlen(p), at = 0;
			if (len > room) { len = room; while (len > 20 && p[len] != ' ') len--; if (len == 20) len = room; }
			if (kind != 'D' && kind != 'T') {
				if (first) { const char *w = kind == 'L' ? "Label " : kind == 'R' ? "Reg.  " : "Flag  "; memcpy(lines[n], w, 6); } else memset(lines[n], ' ', 6);
				at = 6;
			}
			memcpy(lines[n] + at, p, (size_t)len); lines[n][at + len] = 0; kinds[n++] = kind;
			p += len; while (*p == ' ') p++;
			first = false;
		}
	}
	if (!n) { strcpy(lines[0], C.lines ? "This program has no description." : "There is no program in memory."); kinds[0] = 'D'; n = 1; }
	header(file_name[0] ? file_name : "Program in memory", "Up, down, page keys = move     ENTER or Back = go on");
	for (;;) {
		for (i = 0; i < ROWS; i++) {
			bool in = top + i < n; char c = in ? kinds[top + i] : 'D';
			text_in(6, 24 + i * 14, 86, in ? lines[top + i] : "", c == 'T' ? C_TITLE : c == 'L' ? C_HI : c == 'D' ? C_FG : C_DIM, C_BG);
		}
		k = wait_event() & 255;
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
		if (r < 0) { say("There is no 15C program in this file.", name); return false; }
		strcpy(m, "Can't read text line "); o += strlen(m);
		while (v / d > 9) d *= 10;
		for (; d; d /= 10) *o++ = (char)('0' + v / d % 10);
		*o++ = '.'; *o = 0;
		say(m, "The program in memory has not changed.");
		return false;
	}
	strcpy(file_name, name); edited = false;
	C.prgm = false; C.seqn = 0;
	return true;
}
static bool save_as(void)
{
	char name[MAXNAME + 1]; int n, k, e, len; static const char digits[] = "1234567890", top[] = "QWERTYUIOP";
	if (!C.lines) { say("There is no program in memory.", ""); return false; }
	strcpy(name, file_name); n = (int)strlen(name);
	if (n > 4) n -= 4;
	name[n] = 0;
	header("Save the program", "Letters, SHIFT + Q to P = digits, - = SHIFT + A     ENTER = save     Back = don't");
	for (;;) {
		char s[60]; strcpy(s, name); strcat(s, "_"); strcat(s, ".15c");
		text(6, 40, "Name:", C_FG, C_BG); text_in(42, 40, 60, s, C_HI, C_BG);
		k = wait_event();
		if ((k & 255) == K_BACK) return false;
		if ((k & 255) == K_ENTER) { if (n) break; continue; }
		if ((k & 255) == K_DEL) { if (n) name[--n] = 0; continue; }
		if (n >= 24) continue;
		if (k < 26) name[n++] = (char)('A' + k);
		else if (k >= EV_SHIFT && k < EV_SHIFT + 26) { const char *p = strchr(top, 'A' + (k & 255)); if (p) name[n++] = digits[p - top]; else if ((k & 255) == 0) name[n++] = '-'; }
		else if (k == K_SPACE) name[n++] = ' ';
		name[n] = 0;
	}
	strcat(name, ".15c");
	if (card_has(name) && !ask("This file is on the card already. Replace it?", name)) return false;
	len = prog_export((char *)card_buf, sizeof card_buf);
	e = card_write(name, card_buf, len);
	if (e) { say("Not saved.", card_error(e)); return false; }
	strcpy(file_name, name); edited = false;
	return true;
}
static void help(void)
{
	static const char *const h[] = {
		"All 40 keys of the 15C are on the touch pad. The picture shows each one's EX-word key.",
		"", "Other EX-word keys", "  Up / down        R\x18 / R\x19                  Page up / down   BST / SST",
		"  Left or right    x\6y                      Del              \x1b   SHIFT + Del = CLx",
		"  Back             stops a program, cancels half an instruction, or opens the menu",
		"  Speaker key      menu                     SHIFT + ENTER    LSTx",
		"  SHIFT + W LBL    SHIFT + F FIX            SHIFT + K SOLVE  SHIFT + Z \13",
		"  SHIFT + H HYP    SHIFT + U USER           SHIFT + A to E   labels: f A to f E",
		"", "Using a program", "  Choose it in the menu. Its description says what to do. SHIFT + A starts label A.",
		"  Any key stops it, and R/S (K) goes on.",
		"", "Writing one", "  g P/R (G K) switches to program mode and back. New lines go after the one shown.",
		"  \x1b deletes that line. SST and BST move. GTO CHS 012 goes to line 12.",
		"  f CLR PRGM deletes the whole program.",
		"  Save in the menu makes a .15c file, which HP-15C simulators on a PC can read too.", 0 };
	int i;
	header("RPN15: help", "any key = back");
	for (i = 0; h[i]; i++) text(6, 24 + i * 14, h[i], h[i][0] == ' ' ? C_FG : C_TITLE, C_BG);
	wait_event();
}
static bool menu(void)                                  /* false: leave RPN15 */
{
	static char names[200][MAXNAME + 1]; static const char *const first[] = { "About the program in memory", "Save the program in memory", "Help", "Leave RPN15" };
	int n = card_list(names, 200), at = n ? 4 : 0, top = 0, i, k; bool draw = true;
	enum { SEEN = 19 };
	for (i = 0; i < n; i++) if (!strcmp(names[i], file_name)) at = 4 + i;
	for (;;) {
		if (draw) header("RPN15: programs on the card, in \\RPN15\\", "Up, down, page keys = move     ENTER = choose     Back = calculator");
		draw = false;
		if (at < 0) at = 0;
		if (at > n + 3) at = n + 3;
		if (at < 4) top = 0; else if (at - top >= SEEN) top = at - SEEN + 1; else if (at < top) top = at;
		for (i = 0; i < SEEN; i++) {
			int j = top + i; const char *s = j < 4 ? first[j] : j < n + 4 ? names[j - 4] : j == 4 && !n ? "(no .15c files. Put them in the RPN15 folder of the card)" : "";
			text_in(12, 26 + i * 14, 84, s, j == at ? C_BG : j < 4 ? C_HI : C_FG, j == at ? C_HI : C_BG);
		}
		k = wait_event() & 0x1fff;
		if (k == K_UP) at--; else if (k == K_DOWN) at++; else if (k == K_PGUP) at -= SEEN - 1; else if (k == K_PGDN) at += SEEN - 1;
		else if (k == K_BACK || k == K_AUDIO) return true;
		else if (k < 26) {                      /* a letter: the next name that starts with it */
			for (i = 1; i <= n; i++) { int j = (at - 4 + i + n) % n; if (at < 4) j = i - 1; if ((names[j][0] & ~32) == 'A' + k) { at = 4 + j; break; } }
		} else if (k == K_ENTER) {
			draw = true;
			if (at == 0) about();
			else if (at == 1) { if (save_as()) return true; }
			else if (at == 2) help();
			else if (at == 3) return false;
			else if (!(edited && C.lines) || ask("The program in memory has not been saved. Replace it?", file_name)) if (load(names[at - 4])) { about(); return true; }
		}
	}
}

/* ---------- the calculator ---------- */
/* what the EX-word's keys do: one 15C key, or f or g (42, 43) and a key */
static const u8 plain[26] = { K_CHS, K_DOT, K_SUB, K_RCL, 3, K_F, K_G, K_GTO, 8, K_GSB, K_RS, K_SST, K_SIGMA, K_EEX, 9, 0, 1, 4, K_STO, 5, 7, K_ADD, 2, K_MUL, 6, K_DIV };
static const u8 shifted[26][2] = { { K_F, 11 }, { K_F, 12 }, { K_F, 13 }, { K_F, 14 }, { K_F, 15 }, { K_F, 7 }, { K_G, 13 }, { K_F, K_GTO }, { K_F, K_TAN }, { K_F, K_COS },
	{ K_F, K_DIV }, { K_G, 12 }, { K_F, K_CHS }, { K_EXP }, { K_COS }, { K_G, K_EEX }, { K_G, K_SQRT }, { K_SQRT }, { K_SIN }, { K_TAN }, { K_F, K_RCL }, { K_INV }, { K_F, K_SST },
	{ K_POW }, { K_POW10 }, { K_F, K_MUL } };
static int press(int k) { int before = C.lines, r; ins i = C.prog[C.pc]; r = calc_press(k); if (C.prgm && (C.lines != before || C.prog[C.pc] != i) && C.lines != before) edited = true; return r; }
/* with USER on, the top row's five keys and their f functions change places. A key that says √x should still mean √x */
static int press2(int a, int b)
{
	if (C.err != NO_ERR) return press(a);           /* the key after an error only clears it */
	if (C.user && !C.seqn && a == K_F && b >= 11 && b <= 15) return press(b);
	if (C.user && !C.seqn && !b && a >= 11 && a <= 15) { press(K_F); return press(a); }
	if (!b) return press(a);
	if (C.seqn == 1 && (C.seq[0] == K_F || C.seq[0] == K_G)) C.seqn = 0;
	press(a);
	return press(b);
}
static bool calculator(void)                            /* false: leave */
{
	int k, r, show = SHOW_X, was_shift = 0; bool dirty = true, blink = false; u32 changed = 0, t, next = 0; bool unsaved = false;
	calc_screen();
	for (;;) {
		if (C.run) {                            /* a program */
			int s = STEP_MORE; u32 from = ex_now(); bool shown = false;
			while (s == STEP_MORE) {
				s = calc_step();
				if (!shown && (int)(ex_now() - from) > 12) { calc_refresh(SHOW_RUNNING); shown = true; }
				if (in_event() >= 0) { calc_stop(); break; }
			}
			show = SHOW_X;
			calc_refresh(SHOW_X);
			if (s == STEP_PAUSE && C.run) {
				for (from = ex_now(); C.run && ex_now() - from < 128; ) if (in_event() >= 0) calc_stop();
			}
			dirty = true; unsaved = true; changed = ex_now();
			continue;
		}
		if (dirty) { calc_refresh(show); dirty = false; }
		k = in_event();
		if (in_shift() != was_shift) { was_shift = in_shift(); dirty = true; }
		t = ex_now();
		if (k < 0) {
			if (C.flag[9] && !C.prgm && C.err == NO_ERR && show == SHOW_X && (int)(t - next) >= 0) { blink = !blink; next = t + 48; calc_refresh(blink ? SHOW_BLANK : SHOW_X); }
			if (unsaved && t - changed > 15 * 128 && !C.seqn) { save_state(); unsaved = false; }           /* in case the power goes */
			continue;
		}
		dirty = true; unsaved = true; changed = t; blink = false;
		if (show != SHOW_X) show = SHOW_X;
		r = PRESS_OK;
		if (k >= EV_PAD) {
			int c = face_code[(k - EV_PAD) / 10][(k - EV_PAD) % 10];
			r = c == K_ON ? PRESS_ON : press(c);
		} else switch (k) {
		case K_ENTER: r = press(K_ENT); break;
		case K_ENTER + EV_SHIFT: r = press2(K_G, K_ENT); break;
		case K_DEL: r = press(K_BSP); break;
		case K_DEL + EV_SHIFT: r = press2(K_G, K_BSP); break;
		case K_UP: r = press2(K_G, K_RDN); break;
		case K_DOWN: r = press(K_RDN); break;
		case K_LEFT: case K_RIGHT: r = press(K_XY); break;
		case K_PGUP: r = press2(K_G, K_SST); break;
		case K_PGDN: r = press(K_SST); break;
		case K_AUDIO: r = PRESS_ON; break;
		case K_BACK: if (C.seqn) C.seqn = 0; else if (C.err != NO_ERR) C.err = NO_ERR; else r = PRESS_ON; break;
		default:
			if (k < 26) r = press2(plain[k], 0);
			else if (k >= EV_SHIFT && k < EV_SHIFT + 26) r = press2(shifted[k - EV_SHIFT][0], shifted[k - EV_SHIFT][1]);
		}
		if (r == PRESS_ON) {
			C.seqn = 0; C.in.on = false;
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
	calc_reset();
	if (load_state()) { fill_state(); saved_sum = state.sum; }
	C.run = false; C.seqn = 0;
	calculator();
	if ((e = save_state())) say("The calculator's memory was not saved.", card_error(e));
	in_close();
	return 0;
}
