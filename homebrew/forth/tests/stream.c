/* stream.c - instead of the screen and the keyboard: input from \FORTH\IN.TXT, output to \FORTH\OUT.TXT. For pForth's own tests. */
#include "../hal/ex.h"
static u8 in[65536], out[300000]; static int n_in = -1, at, n_out;
struct screen S; int S_shape; bool S_edit, ex_stop; extern int ex_count;
bool ex_open(void)
{
	int fd = sys_open("\\\\crd0\\FORTH\\IN.TXT", 1);
	n_in = sys_read(fd, in, sizeof in); sys_close(fd); sys_delete("\\\\crd0\\FORTH\\IN.TXT");
	return true;
}
void ex_close(void)
{
	int fd, i, n;
	sys_create("\\\\crd0\\FORTH\\OUT.TXT", 1);
	fd = sys_open("\\\\crd0\\FORTH\\OUT.TXT", 2);
	for (i = 0; i < n_out; i += n) { n = n_out - i > 4096 ? 4096 : n_out - i; sys_write(fd, out + i, n); }
	sys_close(fd);
}
void ex_putc(int c) { if (n_out < (int)sizeof out) out[n_out++] = (u8)c; }
void ex_help(const char *s) { (void)s; }
void ex_at(int x, int y) { (void)x; (void)y; }
void ex_show(void) { }
int ex_key(void) { return at < n_in ? in[at++] : 4; }
bool ex_key_ready(void) { return at < n_in; }
u32 ex_now(void) { return *RSEC * 128u; }
void ex_clock(int t[6]) { memset(t, 0, 6 * sizeof *t); }
int ex_poll(void) { ex_count = 100000; return 0; }
int ex_accept(char *to, int max, bool prompt)
{
	int n = 0, c;
	(void)prompt;
	while (n < max && (c = ex_key()) != '\n' && c != 4) { to[n++] = (char)c; ex_putc(c); }
	ex_putc(' ');
	return n;
}
int sdTerminalOut(char c) { ex_putc(c); return 0; }
int sdTerminalEcho(char c) { ex_putc(c); return 0; }
int sdTerminalFlush(void) { return 0; }
void sdTerminalInit(void) { }
void sdTerminalTerm(void) { }
int sdQueryTerminal(void) { return ex_key_ready() ? -1 : 0; }
int sdTerminalIn(void) { return ex_key(); }
int sdSleepMillis(int ms) { (void)ms; return 0; }
