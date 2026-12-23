#!/bin/sh
# Build EXZIM.BIN (Ubuntu: apt install gcc-sh-elf binutils-sh-elf). lcd.h, colors.h, font8x12.h, sys.S, sysseek.S are copies from ../sdload.
# keymap.h comes from ../keymap.
set -e
cd "$(dirname "$0")"
F="-mb -m4a-nofpu -mrenesas -Os -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function"
for f in sys sysseek; do sh-elf-gcc $F -c $f.S -o $f.o; done
sh-elf-gcc $F -c exzim.c -o exzim.o
sh-elf-gcc $F -T exzim.ld exzim.o sys.o sysseek.o -lgcc -o exzim.elf
sh-elf-objcopy -O binary exzim.elf EXZIM.BIN
sh-elf-nm exzim.elf | grep _heap
ls -l EXZIM.BIN
