/* ex_words.c - the words that pForth gets from us. The names in capitals are the raw ones; ex.fth builds the friendly words on them.
 * The PC that builds the dictionary compiles this file too (HOST): it only needs the names and their order. */
#include "pf_all.h"

#ifdef HOST
#define WORD(name) static cell_t name(void) { return 0; }
WORD(w_accept) WORD(w_edit) WORD(w_files) WORD(w_list) WORD(w_name) WORD(w_ms) WORD(w_time) WORD(w_at)
#else
#include "ex.h"
/* a file name from Forth, with .FTH added when it has no dot, as a counted string. The last 8 are kept, for files that load files */
static cell_t w_name(cell_t a, cell_t n)
{
	static char names[8][80]; static int at;
	char *to = names[at = (at + 1) & 7]; int i, dot = 0;
	if (n > 70) n = 70;
	for (i = 0; i < n; i++) { to[i + 1] = ((char *)a)[i]; dot |= to[i + 1] == '.'; }
	if (!dot && n > 0) { memcpy(to + 1 + n, ".FTH", 4); n += 4; }
	to[0] = (char)n;
	to[n + 1] = 0;
	return (cell_t)to;
}
static cell_t w_accept(cell_t a, cell_t n)
{
	bool prompt = (ucell_t)a == gCurrentTask->td_SourcePtr;
	if (n <= 0 || (ucell_t)a < BIG_BASE || (ucell_t)a >= BIG_END || (ucell_t)n > BIG_END - (ucell_t)a) return 0;
	n = ex_accept((char *)a, n, prompt);
	gCurrentTask->td_OUT = n + 1;
	return n;
}
static void w_edit(cell_t name) { ex_edit((char *)name + 1); }
static void w_files(void) { ex_files(); }
static cell_t w_list(cell_t name) { return ex_list((char *)name + 1); }
static cell_t w_ms(void) { u32 t = ex_now(); return (cell_t)(t / 128 * 1000 + t % 128 * 1000 / 128); }
static void w_time(void)                        /* ( -- s m h day month year ) */
{
	int t[6], i;
	ex_clock(t);
	for (i = 5; i >= 0; i--) pfPushToStack(t[i]);
}
static void w_at(cell_t x, cell_t y) { ex_at(x, y); }
#endif

CFunc0 CustomFunctionTable[] = {
	(CFunc0)w_accept, (CFunc0)w_edit, (CFunc0)w_files, (CFunc0)w_list, (CFunc0)w_name, (CFunc0)w_ms, (CFunc0)w_time, (CFunc0)w_at,
};
#if !defined(PF_NO_INIT) && !defined(PF_NO_SHELL)
Err CompileCustomFunctions(void)
{
	int i = 0;
	CreateGlueToC("EX.ACCEPT", i++, C_RETURNS_VALUE, 2);
	CreateGlueToC("EX.EDIT", i++, C_RETURNS_VOID, 1);
	CreateGlueToC("FILES", i++, C_RETURNS_VOID, 0);
	CreateGlueToC("EX.LIST", i++, C_RETURNS_VALUE, 1);
	CreateGlueToC("EX.NAME", i++, C_RETURNS_VALUE, 2);
	CreateGlueToC("MS@", i++, C_RETURNS_VALUE, 0);
	CreateGlueToC("TIME&DATE", i++, C_RETURNS_VOID, 0);
	CreateGlueToC("AT-XY", i++, C_RETURNS_VOID, 2);
	return 0;
}
#endif
