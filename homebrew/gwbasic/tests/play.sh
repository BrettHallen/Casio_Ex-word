#!/bin/sh
# play.sh NAME [files for the card...] - types play/NAME.txt into the real build. Log, pictures and saved files: out/play/NAME/
# SCRIPT=other script, LAUNCHER=1 to start from the real launcher, and FULL, NOFOLDER, SPEED as in emu_gw.c.
cd "$(dirname "$0")" || exit 1
n=$1; shift; t=$PWD; d=$t/out/play/$n; b=$t/../card/HOMEBREW; h=$t/out/f/SDBOOT.BIN
rm -rf "$d"; mkdir -p "$d/eframes"
[ $# = 0 ] && set -- "$t/KEYMAP.DAT"
if [ "$LAUNCHER" ]; then set -- "$h" "$h" "$b/GWBASIC.BIN" "$b/GWBASIC.BIG" "$@"; else set -- "$b/GWBASIC.BIN" "$b/GWBASIC.BIG" "$@"; fi
SEEN=$(awk '$3=="_seen"{print $1}' out/map); KM=$t/KEYMAP.DAT
PIC=$(printf '%x' $((0x$(awk '$3=="_V"{print $1}' out/map) + 23))); export SEEN KM PIC      # 23: where px is in struct gfx
cd "$d" && MAX=${MAX:-600} timeout 300 "$t/emu" "$@" <"$t/play/${SCRIPT:-$n}.txt" >log 2>&1
python3 "$t/view.py" eframes sheet.png 0 9 2>/dev/null
grep -q "returned -2" log
