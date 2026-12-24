#!/bin/sh
# Runs GW-BASIC for the EX-word in an SH-4 emulator with the XD-N4800's own ROM: the recorded sessions, then typed sessions with the
# screen, the keys, the touch pad and the card. Usage: tests/run.sh path/to/C468_NOR.BIN. Every line should start with "ok". Takes about
# two minutes.
cd "$(dirname "$0")" || exit 1
export N4800="${1:-../../../XD-N4800/NOR/C468_NOR.BIN}"
case $N4800 in /*) ;; *) N4800=$PWD/$N4800;; esac
[ -f "$N4800" ] || { echo "dump not found: $N4800"; exit 1; }
rm -rf out; mkdir -p out/f
cc -O2 -w -o emu emu_gw.c || exit 1
STREAM=1 ../build.sh >out/build.txt 2>&1 && MAP=tests/out/map ../build.sh >>out/build.txt 2>&1 || { cat out/build.txt; exit 1; }
./golden.sh
K=$PWD/KEYMAP.DAT; O=$PWD/out/f/OLD.BAS
printf '10 PRINT "OLD"\r\n\032' >"$O"; cp ../../hbl/HBL.BIN out/f/SDBOOT.BIN
ok() {   # name, then lines that must be in the log
	n=$1; shift; l=out/play/$n/log; bad=
	for w; do grep -qF -- "$w" $l || bad="$bad [$w]"; done
	grep -q "NOT BACK" $l && bad="$bad [sound hardware not put back]"
	[ $n = launcher ] || grep -q "RAM changed: 0,.*interrupts on" $l && grep -q "returned -2" $l || bad="$bad [did not end well]"
	if [ "$bad" ]; then echo "FAIL $n: missing$bad"; else echo "ok   $n"; fi
}
./play.sh text & ./play.sh edit & ./play.sh stop & ./play.sh nomap "$O" & ./play.sh guess "$K" "$PWD/../card/BASIC/GUESS.BAS" & wait
./play.sh pause & ./play.sh scroll & ./play.sh overwrite "$K" "$O" & NOFOLDER=1 ./play.sh nofolder "$K" & LAUNCHER=1 ./play.sh launcher & wait
./play.sh shapes "$K" "$PWD/../card/BASIC/SHAPES.BAS" & ./play.sh speed "$K" "$PWD/../card/BASIC/SPEED.BAS" & wait
./play.sh sound & ./play.sh tune "$K" "$PWD/../card/BASIC/TUNE.BAS" & TIMERS=0x1111 SCRIPT=sound ./play.sh nosound & wait       # nosound: the OS has no timer for us
FULL=write SCRIPT=overwrite ./play.sh full "$K" "$O" & FULL=create SCRIPT=overwrite ./play.sh nocreate "$K" "$O" & wait
ok text " 3072" " 5             .7142858" "TEST    .BAS" "card: TEST.BAS 36"
ok edit '10 PRINT "HELLO"' "Break in 10" "low"
ok stop "HI ZORK" "KEY X 23:14:3" "D       .TXT HI      .BAS" "File not found" "card: HO.BAS"
grep -a -A1 '^KEY X' out/play/stop/log | tr -c '0-9\n' ' ' | awk 'NR==1 { a = $3 } NR==2 { n = ($3 - a + 60) % 60; print ((n >= 4 && n <= 5) ? "ok   five sounds" : "FAIL five sounds: " n " s") }'
ok nomap
ok guess "Your guess? 50" "Too low."
ok scroll "LINE 1" "LINE 32" "LINE 56" "PRINT 7" "Break in 20"
ok pause "FOR I=1 TO 30000:NEXT"
grep -a '^23:' out/play/pause/log | python3 -c '
import sys
d = [(lambda a, b: (b - a) % 86400)(*[sum(int(x) * m for x, m in zip(t.split(":"), (3600, 60, 1))) for t in l.split()]) for l in sys.stdin]
d = d[:4]
ok = len(d) == 4 and all(abs(x - w) <= 1 for x, w in zip(d, (5, 3, 4, 0)))     # the last loop is not empty: full speed
print("ok   pause times" if ok else "FAIL pause times", d)'
ok shapes
python3 picture.py out/play/shapes/eframes 320,1,3,5,7 320,0,2,4,6 640,0,15
ok speed "10000 turns:  10 seconds" "182 ticks:  10 seconds"
ok overwrite "card: OLD.BAS 27"
ok nofolder "Disk not Ready" "10 PRINT 1"
ok launcher " 42"
ok full "Disk full" "card: OLD.BAS 17"
ok nocreate "Disk not Ready" "card: OLD.BAS 17"
ok sound "ran dry 0 times" "118 chip writes"
# BEEP; SOUND; PLAY; a tune in the background, legato and so in one piece; BEEP after the chip was off; the lowest note
python3 ../../sound/tests/sound.py out/play/sound/sound.raw 800:250 440:1000 1000:250 523:438 587:438 659:438 784:500 366:1750 800:250 37:500
ok tune "END" "ran dry 0 times"
ok nosound " 0 samples heard"
