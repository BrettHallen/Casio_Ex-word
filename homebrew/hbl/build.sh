#!/bin/sh
# Build HBL.BIN (Ubuntu: apt install gcc-sh-elf binutils-sh-elf). sys.S, lcd.h, colors.h, font8x12.h, sdboot.ld are copies from ../sdload; keymap.h and oswake.h are used by path.
set -e
F="-mb -m4a-nofpu -mrenesas -O2 -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function"
sh-elf-gcc $F -c entry.S -o entry.o
sh-elf-gcc $F -c sys.S -o sys.o
sh-elf-gcc $F -c hbl.c -o hbl.o
sh-elf-ld -T sdboot.ld entry.o hbl.o sys.o -o hbl.elf
sh-elf-objcopy -O binary hbl.elf HBL.BIN
cp HBL.BIN sdcard/SDBOOT.BIN
