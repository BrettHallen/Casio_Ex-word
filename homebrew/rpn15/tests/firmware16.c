/* firmware16.c - plays key sequences recorded from the 16C's own firmware (the Fixtures of github.com/GigaRip/SN16C: only keys and the
 * displays that came out) and compares every display. Built with -DFIRMWARE_TEST: there f f stays f, as on the original.
 *   firmware16 FILE... [-v N: show the first N that differ] */
#include "../core/calc16.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct { const char *s; int k; } keys[] = {
	{ "a", 11 }, { "b", 12 }, { "c", 13 }, { "d", 14 }, { "e", 15 }, { "f", 16 }, { "divide", J_DIV }, { "multiply", J_MUL }, { "subtract", J_SUB }, { "add", J_ADD },
	{ "gsb", J_GSB }, { "gto", J_GTO }, { "hex", J_HEX }, { "dec", J_DEC }, { "oct", J_OCT }, { "bin", J_BIN }, { "rs", J_RS }, { "sst", J_SST }, { "rollDown", J_RDN },
	{ "swap", J_XY }, { "bsp", J_BSP }, { "enter", J_ENT }, { "on", J_ON }, { "shiftF", J_F }, { "shiftG", J_G }, { "sto", J_STO }, { "rcl", J_RCL }, { "dot", J_DOT }, { "chs", J_CHS } };
static int key_of(const char *s)
{
	unsigned i;
	if (s[0] == 'd' && s[1] >= '0' && s[1] <= '9') return s[1] - '0';
	for (i = 0; i < sizeof keys / sizeof *keys; i++) if (!strcmp(keys[i].s, s)) return keys[i].k;
	return -1;
}
static void lamps(char *o)
{
	if (J.shift == J_F) *o++ = 'f';
	if (J.shift == J_G) *o++ = 'g';
	if (J.flag[5]) *o++ = 'G';
	if (J.flag[4]) *o++ = 'C';
	if (J.prgm) *o++ = 'P';
	*o = 0;
}
static char *split(char **p, char c) { char *s = *p, *e; if (!s) return 0; e = strchr(s, c); if (e) { *e = 0; *p = e + 1; } else *p = 0; return s; }
int main(int argc, char **argv)
{
	static char l1[100000], l2[200000], was[100000]; int i, all = 0, bad = 0, show = 5; long presses = 0;
	for (i = 1; i < argc; i++) {
		FILE *f; int n = 0, wrong = 0; bool known = false;
		if (!strcmp(argv[i], "-v")) { show = atoi(argv[++i]); continue; }
		if (!(f = fopen(argv[i], "r"))) { perror(argv[i]); return 1; }
		while (fgets(l1, sizeof l1, f)) {
			char *k, *e, *kp = l1, *ep = l2; bool ok = true; int step = 0;
			if (*l1 == '#' || *l1 == '\n') continue;
			if (*l1 == '!') { known = true; continue; }
			if (!fgets(l2, sizeof l2, f)) break;
			l1[strcspn(l1, "\n")] = 0; l2[strcspn(l2, "\n")] = 0; strcpy(was, l1);
			calc16_reset();
			while (ok && (k = split(&kp, ' ')) && (e = split(&ep, '\t'))) {
				char got[40], lamp[8], *want = split(&e, '|'), *wl = split(&e, '|'), *held = split(&e, '|'); long s = 0;
				step++; presses++;
				calc16_press(key_of(k));
				if (held && strcmp(held, J.peek ? J.peeked : "none")) { ok = false; if (!known && wrong < show) printf("%s\n  key %d (%s) held: \"%s\", ours \"%s\"\n", was, step, k, held, J.peek ? J.peeked : "none"); break; }
				while (J.run && s++ < 200000) calc16_step();
				calc16_display(got); lamps(lamp);
				if (strcmp(got, want) || strcmp(lamp, wl)) { ok = false; if (!known && wrong < show) printf("%s\n  key %d (%s): \"%s\" [%s], ours \"%s\" [%s]\n", was, step, k, want, wl, got, lamp); }
			}
			if (known) { known = false; continue; }         /* the recording's own list of cases where rounding exactly gives another last bit */
			n++; if (!ok) wrong++;
		}
		fclose(f);
		all += n; bad += wrong;
		{ const char *b = strrchr(argv[i], '/'); printf("%-46s %5d right %5d wrong\n", b ? b + 1 : argv[i], n - wrong, wrong); }
	}
	printf("firmware16: %d sequences, %ld keys: %d right %d wrong\n", all, presses, all - bad, bad);
	return bad != 0;
}
