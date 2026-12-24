#!/bin/sh
# Runs Forth for the EX-word in an SH-4 emulator with the XD-N4800's own ROM: pForth's own tests, then typed sessions with the
# screen, the keys, the touch pad and the card. Usage: tests/run.sh path/to/C468_NOR.BIN. Every line should start with "ok".
# Takes about two minutes.
cd "$(dirname "$0")" || exit 1
export N4800="${1:-../../../XD-N4800/NOR/C468_NOR.BIN}"
case $N4800 in /*) ;; *) N4800=$PWD/$N4800;; esac
[ -f "$N4800" ] || { echo "dump not found: $N4800"; exit 1; }
rm -rf out; mkdir -p out/f
./mkemu.sh || { echo "FAIL emulator"; exit 1; }
{ STREAM=1 ../build.sh && MAP=tests/out/map ../build.sh; } >out/build.txt 2>&1 || { cat out/build.txt; exit 1; }
./golden.sh
K=$PWD/KEYMAP.DAT; O=$PWD/out/f/OLD.FTH; C=$PWD/../card/FORTH
printf ': OLD 1 ;\r\n' >"$O"; cp ../../hbl/HBL.BIN out/f/SDBOOT.BIN
ok() {   # name, then lines that must be in the log
	n=$1; shift; l=out/play/$n/log; bad=
	for w; do grep -qF -- "$w" $l || bad="$bad [$w]"; done
	[ $n = launcher ] || grep -q "RAM changed: 0,.*interrupts on" $l && grep -q "returned -2" $l || bad="$bad [did not end well]"
	if [ "$bad" ]; then echo "FAIL $n: missing$bad"; else echo "ok   $n"; fi
}
./play.sh text & ./play.sh errors & ./play.sh stop & ./play.sh line & wait
./play.sh edit & ./play.sh nomap "$O" & ./play.sh overwrite "$K" "$O" & NOFOLDER=1 ./play.sh nofolder "$K" & wait
FULL=write ./play.sh full "$K" "$O" & LAUNCHER=1 ./play.sh launcher & ./play.sh sieve "$K" "$C/SIEVE.FTH" & ./play.sh guess "$K" "$C/GUESS.FTH" & wait
./play.sh life "$K" "$C/LIFE.FTH"
ok text "2 3 + . 5" "12 SQ . 144" "DUP * ;" "FF . 255" "Stack<10> 1 2 3" "23 12 2026" "9 DUP * . 81"
ok errors "Invalid memory address!" "Address not aligned!" "Division by zero!" "Stack underflow!" "Stack overflow!" "Return stack overflow!" "2 2 + . 4"
ok stop "Break" "3 4 * . 12" "V FIVE5 5" "M 20"
ok line "1 . 2 30 + . 1 32" "7 . 7" 'XYZAAAA'
ok edit "SQ.FTH *  line 1, column 15" "5 SQ . 25" "Could not find file SQ.FTH" "Which file?" "Not a usable file name" "card: D.TXT 4"
[ -e out/play/edit/card/SQ.FTH ] && echo "FAIL DELETE"
ok nomap
ok overwrite "card: OLD.FTH 19" ": NEW 2 ;: OLD 1 ;"
[ -e out/play/overwrite/card/SAVE.TMP ] && echo "FAIL SAVE.TMP left behind"
ok full "card: OLD.FTH 11" ": OLD 1 ;" "The card is full"
ok nofolder 'no \FORTH\ folder' "7 . 7"
ok launcher "6 7 * . 42"
ok sieve "1899 primes"
ok guess "Too low."
ok life
