/* calc16cli.c - the 16C on the PC, for the test scripts: load FILE | export FILE | reset | press CODE... | run | line (program mode's display) | d | s | list
 * With -DSH4 it runs on the EX-word and reads \\RPN15\\IN.TXT, as calccli.c does. */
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
static void lamps(char *o) { if (J.shift == J_F) *o++ = 'f'; if (J.shift == J_G) *o++ = 'g'; if (J.flag[5]) *o++ = 'G'; if (J.flag[4]) *o++ = 'C'; if (J.prgm) *o++ = 'P'; *o = 0; }
static void show(void)
{
	char d[40], l[8]; calc16_display(d); lamps(l);
	printf("d|%s|%s|%s\n", d, l, J.peek ? J.peeked : "");
}
static void command(char *line)
{
	char d[600], *p; long steps; int r, n;
	if (!strncmp(line, "load ", 5)) {
#ifdef SH4
		n = card_read(line + 5);
		r = prog_import(card_buf, n); printf("load|%d|%d\n", r, J.lines);
	}
#else
		FILE *f = fopen(line + 5, "rb");
		if (!f) { puts("load|no file"); return; }
		n = (int)fread(file, 1, sizeof file, f); fclose(f);
		r = prog_import(file, n); printf("load|%d|%d\n", r, J.lines);
	} else if (!strncmp(line, "export ", 7)) {
		FILE *f = fopen(line + 7, "wb");
		n = prog_export(out, sizeof out); fwrite(out, 1, (size_t)n, f); fclose(f); printf("export|%d\n", n);
	}
#endif
	else if (!strcmp(line, "reset")) calc16_reset();
	else if (!strncmp(line, "press ", 6)) { for (p = strtok(line + 6, " "); p; p = strtok(0, " ")) if (J.run) { calc16_stop(); while (J.run) calc16_step(); } else if ((r = calc16_press(atoi(p)))) printf("press|%s|%d\n", p, r); }
	else if (!strcmp(line, "watch")) {               /* runs, and shows the display at every PSE and at the end */
		for (steps = 0; J.run && steps < 20000000; steps++) if (calc16_step() == STEP_PAUSE) show();
		show();
	}
	else if (!strncmp(line, "run", 3)) {
		long most = line[3] ? atol(line + 4) : 20000000;
		for (steps = 0; J.run && steps < most; steps++) calc16_step();
		printf("stop|%ld|%d|%d\n", steps, J.err, J.run);
	} else if (!strcmp(line, "d")) show();
	else if (!strcmp(line, "s")) { for (n = 0; n < 4; n++) { calc16_number(d, J.st[n], J.base); printf("s|%s\n", d); } calc16_number(d, J.lx, J.base); printf("l|%s\n", d); }
	else if (!strcmp(line, "list")) for (n = 1; n <= J.lines; n++) { prog_name(d, J.prog[n]); printf("list|%06lx|%s\n", (unsigned long)J.prog[n], d); }
}
#ifndef SH4
int main(void) { static char line[1 << 16]; m16 = true; calc16_reset(); while (fgets(line, sizeof line, stdin)) { line[strcspn(line, "\r\n")] = 0; command(line); fflush(stdout); } return 0; }
#else
#include "sh4stubs.h"
#include "../../big/big.h"
static const struct big_env *E;
void _exit(int code) { E->exit(code); for (;;) ; }
int big_main(const struct big_env *env)
{
	static char in[0x40000]; char *p = in, *q; int n;
	E = env; m16 = true;
	n = card_read("IN.TXT");
	if (n <= 0) return 1;
	memcpy(in, card_buf, (size_t)n);
	calc16_reset();
	while (*p) { q = strchr(p, '\n'); if (q) *q = 0; command(p); if (!q) break; p = q + 1; }
	return card_write("OUT.TXT", result, nresult);
}
#endif
