#!/bin/sh
# Runs RAMTEST.BIN in an SH-4 emulator with the XD-N4800's own ROM and with memory faults switched on.
# Usage: tests/run.sh path/to/C468_NOR.BIN   (run ../build.sh first). Every line should start with "ok".
cd "$(dirname "$0")" || exit 1
export N4800="${1:-../../../XD-N4800/NOR/C468_NOR.BIN}"
[ -f "$N4800" ] || { echo "dump not found: $N4800"; exit 1; }
cc -O2 -w -o emu emu_ram.c || exit 1
rm -rf out; mkdir out
r() {   # name, RAMMODE, keys, text that must be in the emulator's report
	d=out/$1; mkdir -p $d/eframes
	( cd $d && printf "$3" | RAMMODE="$2" ../../emu ../../../RAMTEST.BIN > log 2>&1 )
	if grep -q "$4" $d/log && grep -q "returned -2" $d/log && grep -q "rest of RAM: 0" $d/log && ! grep -q "NOT PRESERVED\|STILL OFF" $d/log
	then echo "ok   $1"; else echo "FAIL $1"; cat $d/log; fi
}
SAME="end: 0,"
# keys: u d k = up, down, KETTEI; F = keep a picture of the screen
r good-1-2      "dirty"  "FkFdkFkFuuk"        "$SAME.*back: 8" &
r no-pattern    "dirty"  "Fuk"                "$SAME.*back: 8" &
r cancelled     ""       "kdkuFddk"           "$SAME" &
r locked        ""       "dkFuuk"             "$SAME" &
r mirror        "mirror" "kFuk"               "$SAME" &
wait
r mirror-zero   "mirror zero"  "kdkkFuuk"        "$SAME" &
r busy          "busy"   "kFuk"               "end: [1-4]," &
r stuck         "stuck"  "kdkkFuuk"           "end: [01]," &
r other-model   "other"  "Fk"                 "$SAME" &
wait
export RAMOUT="$PWD/out/pattern"
r leave         "blank"  "kdkkdkkFk"           "area bytes different"
unset RAMOUT; export RAMIN="$PWD/out/pattern"
r came-back     ""       "Fk"                 "$SAME" &
r came-back-menu ""      "uFuk"               "$SAME" &
r came-back-bad "mostly" "Fk"                 "$SAME" &
r came-back-used "used"  "Fk"                 "$SAME" &
wait
