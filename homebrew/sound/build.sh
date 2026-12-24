#!/bin/sh
# Builds SNDTEST.BIN (the loader from ../big) and SNDTEST.BIG in card/HOMEBREW/. Needs gcc-sh-elf, binutils-sh-elf, python3.
set -e
cd "$(dirname "$0")"
S=../sdload; B=../big; OUT=card/HOMEBREW; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F="-mb -m4a-nofpu -mdiv=call-div1 -mrenesas -Os -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function -I$S"
mkdir -p $OUT
sh-elf-gcc $F -DNAME='"SNDTEST"' -T $S/sdboot.ld $B/bigload.c $B/run.S $S/sys.S -lgcc -o "$T/loader.elf"
sh-elf-objcopy -O binary "$T/loader.elf" $OUT/SNDTEST.BIN
sh-elf-gcc $F -T $B/big.ld -Wl,--no-warn-rwx-segments,--defsym=__big_stack=0x10000 $B/bighdr.S sndtest.c $S/sys.S -lgcc -o "$T/sndtest.elf"
sh-elf-objcopy -O binary "$T/sndtest.elf" "$T/sndtest.raw"
python3 $B/mkbig.py "$T/sndtest.raw" $OUT/SNDTEST.BIG
