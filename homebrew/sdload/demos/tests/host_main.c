/* PC preview entry point: runs demo.c's entry() under host_lcd.h */
#include "../demo.c"
int main(void) { int r = entry(0, 0); printf("entry returned %d\n", r); return r == -2 ? 0 : 1; }
