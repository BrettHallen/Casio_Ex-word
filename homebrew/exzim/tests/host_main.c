#include "../exzim.c"
static u32 lm, li;
static void on_idle(void)
{
	if (getenv("ZSTAT")) fprintf(stderr, "turn: %u page loads, %u instructions (cache %d pages, stack peak %d)\n", Z.misses - lm, Z.instrs - li, Z.npg, Z.spmax);
	lm = Z.misses; li = Z.instrs;
}
int main(void) { return entry(0, 0) == -2 ? 0 : 1; }
