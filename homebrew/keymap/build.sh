#!/bin/sh
# Build KEYMAP.BIN (Ubuntu: apt install gcc-sh-elf binutils-sh-elf). lcd.h, colors.h, font, sys.S and sdboot.ld come from ../sdload.
set -e
cd "$(dirname "$0")"
S=../sdload
F="-mb -m4a-nofpu -mrenesas -Os -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function -I$S"
sh-elf-gcc $F -T $S/sdboot.ld keymap.c $S/sys.S -lgcc -o keymap.elf
sh-elf-objcopy -O binary keymap.elf KEYMAP.BIN
rm keymap.elf
ls -l KEYMAP.BIN
