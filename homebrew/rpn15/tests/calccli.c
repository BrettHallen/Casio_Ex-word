/* calccli.c - the calculator on the PC, for the test scripts. One command per line:
 * On the EX-word side (-DSH4, see sh4.sh) the same program reads \\RPN15\\IN.TXT and writes OUT.TXT, so that the two can be compared.
 * load FILE | export FILE | reset | press KEY... | burst (2000 steps) | run (until it stops; prints pauses) | x | y | fmt NUMBER | doc | list | err */
#include "../core/prog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef SH4
#include "../hal/ex.h"
static char result[0x80000]; static int nresult;
#define printf(...) (nresult += sprintf(result + nresult, __VA_ARGS__))
#define puts(s) printf("%s\n", s)
#else
static uint8_t file[1 << 20];
static char out[1 << 17];
#endif
static num parse(const char *s)
{
	int sign = 1, e = 0, pt = 0; uint64_t m = 0;
	if (*s == '-') { sign = -1; s++; }
	for (; *s && *s != 'e' && *s != 'E'; s++) if (*s == '.') pt = 1; else if (m < 100000000000000000ull) { m = m * 10 + (unsigned)(*s - '0'); e -= pt; } else e += !pt;
	if (*s) e += atoi(s + 1);
	return n_round(n_make(sign, m, e));
}
static void show(const char *what, num a)
{
	char d[64]; calc_number(d, a);
	printf("%s|%s|%s%llue%d\n", what, d, a.s < 0 ? "-" : "", (unsigned long long)a.m, a.s ? a.e - 17 : 0);
}
static void command(char *line)
{
	char d[600], *p; long steps; int r, n, from;
	if (!strncmp(line, "load ", 5)) {
#ifdef SH4
		n = card_read(line + 5);
		r = prog_import(card_buf, n); printf("load|%d|%d\n", r, C.lines);
	}
#else
		FILE *f = fopen(line + 5, "rb");
		if (!f) { puts("load|no file"); return; }
		n = (int)fread(file, 1, sizeof file, f); fclose(f);
		r = prog_import(file, n); printf("load|%d|%d\n", r, C.lines);
	} else if (!strncmp(line, "export ", 7)) {
		FILE *f = fopen(line + 7, "wb");
		n = prog_export(out, sizeof out); fwrite(out, 1, (size_t)n, f); fclose(f); printf("export|%d\n", n);
	}
#endif
	else if (!strcmp(line, "reset")) calc_reset();
	else if (!strncmp(line, "press ", 6)) { for (p = strtok(line + 6, " "); p; p = strtok(0, " ")) if ((r = calc_press(atoi(p)))) printf("press|%s|%d\n", p, r); }
	else if (!strcmp(line, "burst")) { for (n = 0; C.run && n < 2000; n++) calc_step(); }
	else if (!strcmp(line, "run")) {
		for (steps = 0; C.run && steps < 20000000; steps++) if (calc_step() == STEP_PAUSE) show("pause", C.st[0]);
		printf("stop|%ld|%d|%d\n", steps, C.err, C.run);
		if (C.run) calc_stop();
	} else if (!strcmp(line, "x")) show("x", C.st[0]);
	else if (!strcmp(line, "s")) { for (n = 0; n < 4; n++) show("s", C.st[n]); show("i", C.im[0]); show("l", C.lx); }
	else if (!strcmp(line, "d")) { calc_display(d); printf("d|%s\n", d); }
	else if (!strncmp(line, "fmt ", 4)) show("fmt", parse(line + 4));
	else if (!strcmp(line, "list")) for (n = 1; n <= C.lines; n++) { prog_name(d, C.prog[n]); printf("list|%06lx|%s\n", (unsigned long)C.prog[n], d); }
	else if (!strcmp(line, "doc")) { char k; for (from = 0; (from = prog_text(from, &k, d, 500)); ) printf("doc|%c|%s\n", k, d); }
}
#ifdef SH4
#include <reent.h>
void *_sbrk_r(struct _reent *r, ptrdiff_t n) { static char mem[0x8000]; static int at; void *p = mem + at; (void)r; at += n; return at > (int)sizeof mem ? (void *)-1 : p; }
int _kill_r(struct _reent *r, int pid, int sig) { (void)r; (void)pid; (void)sig; return -1; }
int _getpid_r(struct _reent *r) { (void)r; return 1; }
/* sprintf brings these with it, but never calls them */
int _write_r(struct _reent *r, int f, const void *b, size_t n) { (void)r; return -1; }
int _read_r(struct _reent *r, int f, void *b, size_t n) { (void)r; return -1; }
int _close_r(struct _reent *r, int f) { (void)r; return -1; }
long _lseek_r(struct _reent *r, int f, long at, int how) { (void)r; return -1; }
int _fstat_r(struct _reent *r, int f, struct stat *s) { (void)r; return -1; }
int _isatty_r(struct _reent *r, int f) { (void)r; return 0; }
static const struct big_env *E;
void _exit(int code) { E->exit(code); for (;;) ; }
int big_main(const struct big_env *env)
{
	static char in[0x40000], line[8192]; char *p, *e; int n;
	E = env;
	n = card_read("IN.TXT");
	memcpy(in, card_buf, (size_t)n);
	calc_reset();
	for (p = in; *p; p = e + 1) { e = strchr(p, '\n'); memcpy(line, p, (size_t)(e - p)); line[e - p] = 0; command(line); }
	return card_write("OUT.TXT", result, nresult);
}
#else
int main(void)
{
	static char line[8192];
	calc_reset();
	while (fgets(line, sizeof line, stdin)) { line[strcspn(line, "\n")] = 0; command(line); fflush(stdout); }
	return 0;
}
#endif
