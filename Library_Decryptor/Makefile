CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -std=c99 -pedantic
PREFIX  ?= /usr/local

all: exword_decrypt

exword_decrypt: exword_decrypt.c mdsr.c mdsr.h mdsr_table.h
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L -o $@ exword_decrypt.c mdsr.c

test_mdsr: test_mdsr.c mdsr.c mdsr.h mdsr_table.h test_vectors.h
	$(CC) $(CFLAGS) -o $@ test_mdsr.c mdsr.c

test: test_mdsr
	./test_mdsr

install: exword_decrypt
	install -d $(DESTDIR)$(PREFIX)/bin
	install -m 755 exword_decrypt $(DESTDIR)$(PREFIX)/bin/

clean:
	rm -f exword_decrypt test_mdsr

.PHONY: all test install clean
