#!/bin/sh
# Runs SNDTEST in the SH-4 emulator of ../../gwbasic/tests with the XD-N4800's own ROM, whose I2C, clock and timer code runs for real
# against models of the hardware. Usage: tests/run.sh path/to/C468_NOR.BIN. Every line should start with "ok". Takes about 10 seconds.
cd "$(dirname "$0")" || exit 1
export N4800="${1:-../../../XD-N4800/NOR/C468_NOR.BIN}" KM="$PWD/../../gwbasic/tests/KEYMAP.DAT" MAX=60
case $N4800 in /*) ;; *) N4800=$PWD/$N4800;; esac
[ -f "$N4800" ] || { echo "dump not found: $N4800"; exit 1; }
rm -rf out; mkdir out; cc -O2 -w -o out/emu ../../gwbasic/tests/emu_gw.c || exit 1
t=$PWD; b=$PWD/../card/HOMEBREW
run() { mkdir -p "out/$1/eframes"; (cd "out/$1" && printf '{.8}{F}{ENTER}{.8}{ENTER}' | timeout 100 "$t/out/emu" "$b/SNDTEST.BIN" "$b/SNDTEST.BIN" "$b/SNDTEST.BIG" "$KM" >log 2>&1); }
run good & MUTE=1 run nochip & TIMERS=0x1111 run notimer & TIMERS=0xf1ff run free & wait      # a digit for each of the OS's timers: 1 = running, f = none
for n in good nochip notimer free; do
	if grep -q "OS state back" out/$n/log && grep -q "RAM changed: 0,.*interrupts on" out/$n/log && grep -q "returned -2" out/$n/log
	then echo "ok   $n ends well"; else echo "FAIL $n"; tail -5 out/$n/log; fi
done
python3 sound.py out/good/sound.raw
