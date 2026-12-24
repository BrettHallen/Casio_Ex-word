/* ex_edit.c - EDIT: a small full-screen editor for the files in \FORTH\. */
#include "ex.h"
#include <stdlib.h>
#define ROOM 0x40000                            /* the longest file, in characters */
#define PAGE (ROWS - 1)                         /* the first line is the title */
static char *t; static int n, at, top, left, want;      /* text, length, cursor, first character shown, first column shown, column to keep */
static bool changed;
static const char *note;

static int line_start(int p) { while (p > 0 && t[p - 1] != '\n') p--; return p; }
static int line_end(int p) { while (p < n && t[p] != '\n') p++; return p; }
static int up(int p) { p = line_start(p); return p ? line_start(p - 1) : 0; }
static int down(int p) { int e = line_end(p); return e < n ? e + 1 : line_start(p); }
static int col(void) { return at - line_start(at); }
static void to_col(int line, int c) { int e = line_end(line); at = line + c < e ? line + c : e; }

static void put_row(int row, const char *s, int len, int attr)
{
	memset(S.ch[row], ' ', COLS); memset(S.at[row], attr, COLS);
	if (len > COLS) len = COLS;
	if (len > 0) memcpy(S.ch[row], s, (size_t)len);
}
static char *add(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *add_num(char *p, int v) { char d[12]; int i = 0; do d[i++] = (char)('0' + v % 10); while (v /= 10); while (i) *p++ = d[--i]; return p; }
static void draw(const char *name)
{
	char s[COLS + 80], *p = s; int i, l, rows, line = line_start(at), c = at - line, number = 1;
	/* scroll so that the cursor is visible */
	if (line < top) top = line;
	for (rows = 0, l = line; l > top && rows < PAGE; rows++) l = up(l);
	if (rows >= PAGE) { top = line; for (i = 0; i < PAGE - 1; i++) top = up(top); }
	if (c < left) left = c > 8 ? c - 8 : 0;
	if (c >= left + COLS) left = c - COLS + 9;
	for (i = 0; i < line; i++) number += t[i] == '\n';
	p = add(p, name); p = add(p, changed ? " *  " : "    ");
	p = add(p, "line "); p = add_num(p, number); p = add(p, ", column "); p = add_num(p, c + 1);
	if (note) { p = add(p, "    "); p = add(p, note); }
	put_row(0, s, (int)(p - s), note ? 0x3c : 0x31);
	for (l = top, i = 1; i < ROWS; i++) {
		int e = l <= n ? line_end(l) : l;
		if (l > n) { put_row(i, "", 0, 7); continue; }
		put_row(i, t + l + left, e - l - left, 7);
		if (l == line) { S.x = c - left; S.y = i; }
		l = e < n ? e + 1 : n + 1;
	}
	ex_at(S.x, S.y);
}
static bool insert(char c)
{
	if (n >= ROOM) { note = "The file is full"; return false; }
	memmove(t + at + 1, t + at, (size_t)(n - at));
	t[at++] = c; n++;
	return changed = true;
}
static void remove_at(int p) { memmove(t + p, t + p + 1, (size_t)(n - p - 1)); n--; changed = true; }
static bool save(const char *name)
{
	int e;
	note = "Saving"; draw(name); ex_show();
	e = ex_write_file(name, t, n);
	note = e ? ex_error(e) : 0;
	if (!e) changed = false;
	return !e;
}

void ex_edit(const char *name)
{
	static struct screen was; char *data = 0; int size = 0, e, i, k; bool done = false;
	static const char help[] = "   Back = save or leave   SHIFT + left, right = start, end of line";
	e = ex_read_file(name, &data, &size);
	if (e > 0) { const char *s = ex_error(e); while (*s) ex_putc(*s++); ex_putc('\n'); return; }
	if (!(t = malloc(ROOM + 1))) { free(data); const char *s = "Not enough memory\n"; while (*s) ex_putc(*s++); return; }
	n = at = top = left = want = 0;
	changed = false;
	note = e ? "New file" : 0;
	for (i = 0; i < size && n < ROOM; i++) {        /* CR LF and CR become LF, a tab becomes spaces */
		if (data[i] == '\t') { do t[n++] = ' '; while (n < ROOM && (n - line_start(n)) % 4); }
		else if (data[i] != '\r') t[n++] = data[i];
		else if (i + 1 == size || data[i + 1] != '\n') t[n++] = '\n';
	}
	free(data);
	if (i < size) {                                 /* saving would cut the file short */
		const char *s = "The file is too long to edit\n";
		while (*s) ex_putc(*s++);
		free(t);
		return;
	}
	was = S;
	S_edit = true;
	S.attr = 7;
	ex_help(help);
	while (!done) {
		int c = col();
		draw(name);
		k = ex_key();
		note = 0;
		if (k != E_UP && k != E_DOWN && k != E_PGUP && k != E_PGDN) want = -1;
		else if (want < 0) want = c;
		switch (k) {
		case E_UP: to_col(up(at), want); if (line_start(at) == 0 && c == at) at = c; break;
		case E_DOWN: to_col(down(at), want); break;
		case E_PGUP: { int l = line_start(at); for (i = 0; i < PAGE - 1; i++) { l = up(l); top = up(top); } to_col(l, want); break; }
		case E_PGDN: { int l = line_start(at); for (i = 0; i < PAGE - 1; i++) { l = down(l); if (line_end(top) < n) top = down(top); } to_col(l, want); break; }
		case E_LEFT: if (at) at--; break;
		case E_RIGHT: if (at < n) at++; break;
		case E_HOME: at = line_start(at); break;
		case E_END: at = line_end(at); break;
		case 8: if (at) remove_at(--at); break;
		case E_DEL: if (at < n) remove_at(at); break;
		case 13: {                              /* the new line starts under the old one */
			int l = line_start(at), in = 0;
			while (l + in < at && t[l + in] == ' ') in++;
			if (insert('\n')) while (in-- && insert(' ')) ;
			break;
		}
		case E_STOP:
			if (!changed) { done = true; break; }
			note = "Save? Y, N (loses changes), Back = go on";
			draw(name);
			k = ex_key();
			note = 0;
			if (k == 'y' || k == 'Y') done = save(name);
			else if (k == 'n' || k == 'N') done = true;
			break;
		default: if (k >= ' ' && k < 127) insert((char)k);
		}
	}
	free(t);
	S_edit = false;
	ex_help(0);
	S = was;
	ex_putc(0);                                     /* so that the old screen is drawn */
	S = was;
}
