#!/bin/sh
# Runs the loader and BIGTEST in an SH-4 emulator with the XD-N4800's own ROM: from the real launcher and back, then with bad files.
# Usage: tests/run.sh path/to/C468_NOR.BIN   (run ../build.sh first). Every line should start with "ok".
cd "$(dirname "$0")" || exit 1
export N4800="${1:-../../../XD-N4800/NOR/C468_NOR.BIN}"
case $N4800 in /*) ;; *) N4800=$PWD/$N4800;; esac
[ -f "$N4800" ] || { echo "dump not found: $N4800"; exit 1; }
cc -O2 -w -o emu emu_big.c || exit 1
rm -rf out; mkdir out
C=$PWD/../card/HOMEBREW; BIN=$C/BIGTEST.BIN; BIG=$C/BIGTEST.BIG
cp ../../hbl/HBL.BIN out/SDBOOT.BIN
# bad files: python's zlib agrees with the loader's CRC, so only the damage under test is wrong
python3 - "$BIG" <<'P'
import struct, sys, zlib, os
g = open(sys.argv[1], 'rb').read()
def w(name, d, fix=False):
    d = bytearray(d)
    if fix: struct.pack_into('>I', d, 36, zlib.crc32(d[64:]))
    os.makedirs('out/files/' + name); open(f'out/files/{name}/BIGTEST.BIG', 'wb').write(d)
def field(at, v): d = bytearray(g); struct.pack_into('>I', d, at, v); return d
w('cut', g[:300000]); w('empty', b''); w('huge', field(24, 0x8cc00020))
d = bytearray(g); d[350001] ^= 4; w('damaged', d)
w('notbig', b'EXWSDBOOT1' + g[10:])
w('stacktoobig', field(28, 0x1f0000)); w('entry', field(32, 0x74000810))
w('overrun', field(28, 0x8000))        # BIGTEST wants 200 KB of stack: the guard at the bottom must notice
P
r() {   # name, keys, text that must be in the report, image, files...
	n=$1; k=$2; want=$3; img=$4; shift 4
	mkdir -p "out/$n/eframes"
	( cd "out/$n" && printf "$k" | timeout 100 ../../emu "$img" "$@" > log 2>&1 )
	if grep -q "$want" "out/$n/log" && grep -q "returned -2" "out/$n/log" && grep -q "RAM changed: 0,.*interrupts on" "out/$n/log" && ! grep -q "NOT PRESERVED\|LEAKED" "out/$n/log"
	then echo "ok   $n"; else echo "FAIL $n"; cat "out/$n/log"; fi
}
r direct    "Fk"      "big stack: [1-9]"  "$BIN" "$BIG" &
r launcher  "FkFkFuk" "big stack: [1-9]"  "$PWD/out/SDBOOT.BIN" "$PWD/out/SDBOOT.BIN" "$BIN" "$BIG" &
r overrun   "FkFk"    "big stack: [1-9]"  "$BIN" "$PWD/out/files/overrun/BIGTEST.BIG" &
r missing   "Fk"      "big stack: 0"      "$BIN" &
wait
OTHER=1 r other-model "Fk" "card calls: 0" "$BIN" "$BIG" &
SHORT=100000 r card-stops "Fk" "big stack: 0" "$BIN" "$BIG" &
for f in cut empty huge damaged notbig stacktoobig entry; do r $f "Fk" "big stack: 0" "$BIN" "$PWD/out/files/$f/BIGTEST.BIG" & done
wait
