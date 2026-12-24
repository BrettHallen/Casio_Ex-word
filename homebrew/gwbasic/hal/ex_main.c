/* ex_main.c - start and end of GW-BASIC as a big program (see ../../big), and the little that the C library asks for. */
#include "ex.h"
#include <errno.h>
#include <reent.h>
#include <sys/types.h>

const struct big_env *E;
int gw_main(const char *program, bool run_it, const char *banner);

void *_sbrk_r(struct _reent *r, ptrdiff_t n)
{
	static char *top;
	char *was;
	if (!top) top = E->heap;
	was = top;
	if (n > E->heap_end - top || n < E->heap - top) { r->_errno = ENOMEM; return (void *)-1; }
	top += n;
	return was;
}
void _exit(int code) { ex_sound_off(); E->exit(code); for (;;) ; }
int _kill_r(struct _reent *r, int pid, int sig) { (void)r; (void)pid; (void)sig; return -1; }
pid_t _getpid_r(struct _reent *r) { (void)r; return 1; }

int big_main(const struct big_env *env)
{
	E = env;
#ifdef STREAM
	void stream_end(void);
	gw_main(0, false, 0);
	stream_end();
	return 0;
#endif
	if (!ex_open()) return 1;
	gw_main(0, false, "GW-BASIC for EX-word\r\n(C) Copyright Microsoft 1983\r\nMIT license. SYSTEM = back to the launcher\r\n");
	ex_close();
	return 0;
}
