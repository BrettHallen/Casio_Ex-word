#!/bin/sh
# Runs NDUMP/ndump.d01 in the emulator: normal dump, dump to card, and each failure. Usage: tests/run.sh NOR.BIN [outdir for pictures]
set -e
cd "$(dirname "$0")"
O=${2:-/tmp/ndump_test}; mkdir -p "$O"
cc -O2 -w emu_ndump.c -o "$O/emu"
for m in "" card nocreate noopen full badsize nohdr exit; do MODE=$m "$O/emu" ../NDUMP/ndump.d01 "$1" "$O"; done
