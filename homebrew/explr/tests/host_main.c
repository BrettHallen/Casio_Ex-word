/* PC preview entry point: runs explr.c's entry() under tests/host_explr.h */
#include "../explr.c"
int main(void) { int r = entry(0, 0); printf("entry returned %d, %d frames\n", r, nframe); return r == -2 ? 0 : 1; }
