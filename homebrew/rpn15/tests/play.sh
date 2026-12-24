#!/bin/sh
# play.sh NAME [files for the card...] - types play/NAME.txt into the real build. Log, pictures and saved files: out/play/NAME/
# LAUNCHER=1 to start from the real launcher, and FULL, NOFOLDER, SPEED as in emu.c.
cd "$(dirname "$0")" || exit 1
export N4800="${N4800:-$PWD/../../../XD-N4800/NOR/C468_NOR.BIN}"
n=$1; shift; t=$PWD; d=$t/out/play/$n; b=$t/../card/HOMEBREW; h=$t/out/SDBOOT.BIN
rm -rf "$d"; mkdir -p "$d/eframes"
[ $# = 0 ] && set -- "$t/KEYMAP.DAT"
if [ "$LAUNCHER" ]; then set -- "$h" "$h" "$b/RPN15.BIN" "$b/RPN15.BIG" "$@"; else set -- "$b/RPN15.BIN" "$b/RPN15.BIG" "$@"; fi
SHOWN=$(awk '$3=="_shown"{print $1}' out/map); WAS=$(awk '$3=="_was"{print $1}' out/map); KM=$t/KEYMAP.DAT; export SHOWN WAS KM
cd "$d" && MAX=${MAX:-600} timeout 100 "$t/out/emu" "$@" <"$t/play/${SCRIPT:-$n}.txt" >log 2>&1
python3 "$t/view.py" eframes sheet.png 0 9 2>/dev/null
grep -q "returned -2" log
