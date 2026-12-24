#!/bin/sh
# play.sh NAME [files for the card...] - types play/NAME.txt into the real build. Log, pictures and saved files: out/play/NAME/
# SCRIPT=other script, LAUNCHER=1 to start from the real launcher, and FULL, NOFOLDER, SPEED, MAX as in the emulator.
cd "$(dirname "$0")" || exit 1
n=$1; shift; t=$PWD; d=$t/out/play/$n; b=$t/../card/HOMEBREW; h=$t/out/f/SDBOOT.BIN
rm -rf "$d"; mkdir -p "$d/eframes"
[ $# = 0 ] && set -- "$t/KEYMAP.DAT"
if [ "$LAUNCHER" ]; then set -- "$h" "$h" "$b/FORTH.BIN" "$b/FORTH.BIG" "$@"; else set -- "$b/FORTH.BIN" "$b/FORTH.BIG" "$@"; fi
SEEN=$(awk '$3=="_seen"{print $1}' out/map); KM=$t/KEYMAP.DAT; export SEEN KM
cd "$d" && MAX=${MAX:-600} timeout 300 "$t/out/emu" "$@" <"$t/play/${SCRIPT:-$n}.txt" >log 2>&1
python3 "$t/view.py" eframes sheet.png 0 9 2>/dev/null
grep -q "returned -2" log
