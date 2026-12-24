#!/bin/sh
# Builds BIGTEST.BIN (the loader) and BIGTEST.BIG (the program) in card/HOMEBREW/. Needs gcc-sh-elf, binutils-sh-elf, python3.
# For another program: "loader NAME", then compile, link and convert it as BIGTEST is below.
set -e
cd "$(dirname "$0")"
S=../sdload; OUT=card/HOMEBREW; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
# -mdiv=call-div1: the distribution's libgcc has no other division routine for this processor type
F="-mb -m4a-nofpu -mdiv=call-div1 -mrenesas -Os -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function -I$S"
mkdir -p $OUT
loader() {   # NAME: makes NAME.BIN, which starts \HOMEBREW\NAME.BIG
	sh-elf-gcc $F -DNAME="\"$1\"" -T $S/sdboot.ld bigload.c run.S $S/sys.S -lgcc -o $T/$1.elf
	sh-elf-objcopy -O binary $T/$1.elf $OUT/$1.BIN
	ls -l $OUT/$1.BIN
}
loader BIGTEST
sh-elf-gcc $F -T big.ld -Wl,--no-warn-rwx-segments,--defsym=__big_stack=0x40000 bighdr.S bigtable.S bigtest.c $S/sys.S -lgcc -o $T/bigtest.elf
sh-elf-objcopy -O binary $T/bigtest.elf $T/bigtest.raw
python3 mkbig.py $T/bigtest.raw $OUT/BIGTEST.BIG
