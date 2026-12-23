/* PC preview entry point for snake.c (autopilot steers) */
#include "../snake.c"
int main(void) { int r = entry(0, 0); printf("entry returned %d\n", r); return r == -2 ? 0 : 1; }
