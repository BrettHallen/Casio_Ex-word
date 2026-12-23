/* PC build of keymap.c, using the fake screen, keyboard and card from exzim/tests/host.h */
#include "../keymap.c"
static void on_idle(void) {}
void *memset(void *d, int c, __SIZE_TYPE__ n) { char *a = d; while (n--) *a++ = (char)c; return d; }   /* host.h renames it to z_memset */
int main(void) { return entry(0, 0) == -2 ? 0 : 1; }
