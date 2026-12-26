/* sh4stubs.h - what the C library's sprintf asks for, for the test programs that run on the EX-word (sh4.sh) */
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
