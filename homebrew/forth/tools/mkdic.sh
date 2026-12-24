#!/bin/sh
# mkdic.sh OUT.h - compiles pForth's Forth files and hal/ex.fth on the PC into the dictionary that is built into FORTH.BIG.
# The PC program has 32-bit cells and keeps the dictionary big-endian, like the EX-word. Needs a cc with -m32 (gcc-multilib).
set -e
cd "$(dirname "$0")/.."
OUT=$1; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
C=core/csrc
${HOSTCC:-cc} -m32 -O1 -w -fsigned-char -D_DEFAULT_SOURCE -DHOST -DPF_BIG_ENDIAN_DIC -I$C -o "$T/pforth" $C/*.c $C/paging/*.c \
	$C/stdio/pf_fileio_stdio.c $C/posix/pf_io_posix.c hal/ex_words.c
cp core/fth/*.fth hal/ex.fth "$T"
grep -v history.fth core/fth/loadp4th.fth >"$T/loadp4th.fth"      # the line editor is in hal/ex_term.c
cd "$T"
timeout 60 ./pforth -i system.fth >log1.txt </dev/null || { tail -20 log1.txt; exit 1; }
printf 'include ex.fth\nc" ex.dic" save-forth bye\n' | timeout 20 ./pforth -dpforth.dic >log2.txt 2>&1
grep -qi "error\|THROW" log1.txt log2.txt && { cat log2.txt; grep -i "error\|THROW" log1.txt; exit 1; }
cd - >/dev/null
python3 tools/dic2h.py "$T/ex.dic" "$OUT"
[ -z "$KEEP" ] || cp -r "$T" "$KEEP"
