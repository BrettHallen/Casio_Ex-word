/* big.h - what a big program and its loader agree on. See README.md.
 *
 * A big program is two files in \HOMEBREW\ on the card: NAME.BIN, the loader the Homebrew Launcher starts, and NAME.BIG, the
 * program itself. The loader puts NAME.BIG at BIG_BASE, zeroes its .bss, gives it a stack of its own and calls its entry:
 *
 *     int big_main(const struct big_env *env)          return anything, or call env->exit(code) from any depth
 *
 * Don't write to 0x74000800-0x74007FFF: the loader stays there and gets control back at the end. */
#ifndef BIG_H
#define BIG_H
#define BIG_BASE  0x8ca00000u          /* 2 MB that RAMTEST found free on the XD-N4800 (C468). No other model is tested */
#define BIG_END   0x8cc00000u
#define BIG_MAGIC "EXWBIGAPP1"         /* and 6 zero bytes */
struct big_hdr {                       /* the first 64 bytes of the file. mkbig.py fills in `file` and `crc` */
	char magic[16];
	unsigned base, file, end;          /* BIG_BASE; bytes in the file; first address after .bss */
	unsigned stack, entry, crc;        /* bytes of stack wanted; entry address; CRC-32 of the file after this header */
	unsigned spare[6];
};
struct big_env {
	unsigned *os_arg, dispatcher;      /* what the OS gave the loader */
	char *heap, *heap_end;             /* free memory between .bss and the stack */
	char *stack, *stack_end;
	void (*exit)(int);
	const char *path;                  /* of NAME.BIG */
	int load_secs;                     /* how long loading took */
};
#endif
