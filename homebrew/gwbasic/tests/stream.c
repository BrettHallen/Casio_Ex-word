/* stream.c - instead of the screen and the keyboard: input from \BASIC\IN.TXT, output to \BASIC\OUT.TXT. For the recorded sessions. */
#include "../hal/ex.h"
static u8 in[65536], out[200000]; static int n_in = -1, at, n_out;
static int byte(void)
{
	if (n_in < 0) { int fd = sys_open("\\\\crd0\\BASIC\\IN.TXT", 1); n_in = sys_read(fd, in, sizeof in); sys_close(fd); sys_delete("\\\\crd0\\BASIC\\IN.TXT"); }
	return at < n_in ? in[at++] : -1;
}
bool hal_screen(void) { return false; }
void hal_putc(int c) { if (n_out < (int)sizeof out) out[n_out++] = (u8)c; }
void hal_flush(void) { }
int hal_getc(void) { return byte(); }
int hal_getline(uint8_t *b, int max)
{
	int n = 0, c = byte();
	if (c < 0) return -1;
	for (; c >= 0 && c != '\n'; c = byte()) if (c != '\r' && n < max) b[n++] = (u8)c;
	return n;
}
bool hal_wraps(void) { return false; }
void stream_end(void)
{
	int fd, i, n;
	sys_create("\\\\crd0\\BASIC\\OUT.TXT", 1);
	fd = sys_open("\\\\crd0\\BASIC\\OUT.TXT", 2);
	for (i = 0; i < n_out; i += n) { n = n_out - i > 4096 ? 4096 : n_out - i; sys_write(fd, out + i, n); }
	sys_close(fd);
}
