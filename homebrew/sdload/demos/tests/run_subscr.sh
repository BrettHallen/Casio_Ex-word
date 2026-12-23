#!/bin/sh
# Runs SUBSCR.BIN in the SH-4 emulator against the real OS code in the XD-N4800 dump, once with the small panel on at the
# start and once with it off. Run ../build.sh first. Expected: every line "ok". Pictures of the panel go in sub_on/ and sub_off/.
cd "$(dirname "$0")" && cc -O2 -w -o emu_subscr emu_subscr.c || exit 1
DUMP=../../../../XD-N4800/NOR/C468_NOR.BIN; r=0
for m in on off; do mkdir -p sub_$m; ./emu_subscr "$DUMP" ../SUBSCR.BIN $m sub_$m || r=1; done
exit $r
