#!/bin/sh
# Build RAMTEST.BIN (Ubuntu: apt install gcc-sh-elf binutils-sh-elf). lcd.h, colors.h, font and sdboot.ld come from ../sdload.
set -e
cd "$(dirname "$0")"
S=../sdload
F="-mb -m4a-nofpu -mrenesas -Os -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function -I$S"
sh-elf-gcc $F -T $S/sdboot.ld ramtest.c -lgcc -o ramtest.elf
sh-elf-objcopy -O binary ramtest.elf RAMTEST.BIN
rm ramtest.elf
[ "$(wc -c < RAMTEST.BIN)" -le 26624 ] || { echo "too big: the last 4 KB of the window is the save buffer"; exit 1; }
ls -l RAMTEST.BIN
