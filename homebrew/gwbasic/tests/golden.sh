#!/bin/sh
# Runs the project's recorded sessions (transcripts of Microsoft's own 1983 code) on the SH-4 build. Called by run.sh.
cd "$(dirname "$0")" || exit 1
one() {
	d=out/g/$1; mkdir -p $d/eframes $d/in; cp golden/$1.in $d/in/IN.TXT
	( cd $d; MAX=2000 timeout 200 ../../../emu ../../GWBASIC.BIN ../../GWBASIC.BIG in/IN.TXT ../../../KEYMAP.DAT </dev/null >log 2>&1 )
	if cmp -s $d/card/OUT.TXT golden/$1.out; then echo "ok   session $1"; else echo "FAIL session $1: $(tail -1 $d/log)"; fi
}
if [ "$1" ]; then one "$1"; exit; fi
rm -rf out/g
for f in golden/*.in; do basename "$f" .in; done | xargs -n1 -P4 ./golden.sh
