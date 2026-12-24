#!/bin/sh
# Runs pForth's own tests on the SH-4 build and on plain pForth on the PC, and compares the two outputs. Called by run.sh.
cd "$(dirname "$0")" || exit 1
C=../core/csrc
if [ ! -x out/pc/pforth ]; then
	mkdir -p out/pc
	cc -m32 -O1 -w -fsigned-char -D_DEFAULT_SOURCE -DHOST -I$C -o out/pc/pforth $C/*.c $C/paging/*.c $C/stdio/pf_fileio_stdio.c \
		$C/posix/pf_io_posix.c ../hal/ex_words.c || exit 1
	cp ../core/fth/*.fth out/pc; grep -v history.fth ../core/fth/loadp4th.fth >out/pc/loadp4th.fth
	( cd out/pc; timeout 60 ./pforth -i system.fth >log </dev/null ) || { echo "FAIL pForth on the PC"; exit 1; }
fi
one() {
	d=out/g/$1; mkdir -p $d/eframes $d/in $d/pc; cp ../core/fth/*.fth $d/in; cp ../core/fth/*.fth out/pc/pforth.dic $d/pc
	sed -i '/fp-require-e/d' $d/in/t_file.fth $d/pc/t_file.fth        # a word that only the floating-point version has
	printf 'trace-stack off\ninclude %s.fth\nA line for ACCEPT\nbye\n' $1 | tee $d/in/IN.TXT >$d/pc/in
	( cd $d/pc; timeout 10 ../../../pc/pforth -dpforth.dic <in >../pc.txt 2>&1 )
	( cd $d; MAX=400 timeout 60 ../../emu ../../FORTH.BIN ../../FORTH.BIG in/*.TXT in/t*.fth in/siev.fth ../../../KEYMAP.DAT in/coretest.fth </dev/null >log 2>&1 )
	for f in $d/pc.txt $d/card/OUT.TXT; do tr -d '\r' <$f | sed -e '1,/Include '$1'/d' -e 's/include added.*//' -e 's/ *$//' >$f.cmp; done
	if [ -s $d/pc.txt.cmp ] && cmp -s $d/pc.txt.cmp $d/card/OUT.TXT.cmp; then echo "ok   test $1"; else echo "FAIL test $1: $(tail -1 $d/log)"; fi
}
if [ "$1" ]; then one "$1"; exit; fi
rm -rf out/g
for t in t_corex t_strings t_locals t_alloc t_file t_include coretest t_tools; do echo $t; done | xargs -n1 -P4 ./golden.sh
