#!/bin/sh
# The emulator is GW-BASIC's, with our folder and our SHIFT symbols. The rest of it is the same machine.
cd "$(dirname "$0")" || exit 1
mkdir -p out
sed -e 's/BASIC/FORTH/g' -e 's|"=,;-3\*/(8)\\":?.9014+57$2>6<"|"=!;-3*/(8)\\":?.9014+57@2>6<"|' ../../gwbasic/tests/emu_gw.c >out/emu.c
grep -q '+57@2' out/emu.c && cc -O2 -w -o out/emu out/emu.c
