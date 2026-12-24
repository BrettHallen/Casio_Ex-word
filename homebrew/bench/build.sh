#!/bin/sh
# Build BENCH.BIN (Ubuntu: apt install gcc-sh-elf binutils-sh-elf). lcd.h, colors.h, font, sys.S and sdboot.ld come from ../sdload,
# sysseek.S from ../exzim. Another compiler or other flags give other speeds: raise VERSION in bench.c if you change them.
set -e
cd "$(dirname "$0")"
S=../sdload
F="-mb -m4a-nofpu -mrenesas -O2 -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function -I$S"
sh-elf-gcc $F -T $S/sdboot.ld bench.c $S/sys.S ../exzim/sysseek.S -lgcc -o bench.elf
sh-elf-objcopy -O binary bench.elf BENCH.BIN
rm bench.elf
[ "$(wc -c < BENCH.BIN)" -le 14336 ] || { echo "too big: the second half of the window is the work buffer"; exit 1; }
ls -l BENCH.BIN
