/* ex_main.c - start and end of Forth as a big program (see ../../big), and the little that the C library asks for. */
#include "ex.h"
#include "pf_all.h"
#include <errno.h>
#include <reent.h>
#include <sys/types.h>

const struct big_env *E;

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
void _exit(int code) { ex_close_files(); ex_close(); E->exit(code); for (;;) ; }
int _kill_r(struct _reent *r, int pid, int sig) { (void)r; (void)pid; (void)sig; return -1; }
pid_t _getpid_r(struct _reent *r) { (void)r; return 1; }

int big_main(const struct big_env *env)
{
	ExecToken start = 0;
	E = env;
	if (!ex_open()) return 1;
	ex_guard_init();
	pfSetQuiet(1);                                  /* its own greeting is about the PC */
	if (pfInitialize(0, 0, &start) == 0) {
		pfSetQuiet(0);
		pfMessage("Forth for EX-word (pForth " PFORTH_VERSION_NAME ")\n"
			"EDIT name, LOAD name, LIST name, FILES. BYE = back to the launcher\n");
		pfQuit();
		pfTerminate();
	} else { S_shape = 0; pfMessage("Forth could not start. Press a key."); ex_key(); }
	ex_close_files();
	ex_close();
	return 0;
}
