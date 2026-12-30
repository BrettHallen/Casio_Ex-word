#!/bin/sh
# Runs NDUMP/ndump.d01 in the emulator: normal dump, dump to card, and each failure. Usage: tests/run.sh NOR.BIN [outdir for pictures]
set -e
R=$(realpath "$1"); cd "$(dirname "$0")"
O=${2:-/tmp/ndump_dp4_test}; mkdir -p "$O"
cc -O2 -w emu_ndump.c -o "$O/emu"
for m in "" card nocreate noopen full badsize nohdr exit norom zerorom noclock nokey held; do MODE=$m "$O/emu" ../NDUMP/ndump.d01 "$R" "$O"; done
