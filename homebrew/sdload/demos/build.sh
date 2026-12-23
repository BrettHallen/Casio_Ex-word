#!/bin/sh
# Build DEMO.BIN, KEYVIEW.BIN, SCREEN.BIN, SNAKE.BIN, SUBSCR.BIN (Ubuntu: apt install gcc-sh-elf binutils-sh-elf)
set -e
cd "$(dirname "$0")"
F="-mb -m4a-nofpu -mrenesas -O2 -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function"
b() {	# b <source> <output name> [extra flags]
	sh-elf-gcc $F $3 -c $1.c -o $2.o
	sh-elf-gcc $F -T ../sdboot.ld $2.o -lgcc -o $2.elf
	sh-elf-objcopy -O binary $2.elf $(echo $2 | tr a-z A-Z).BIN
}
b demo demo
b keyview keyview
b screen screen
b snake snake
b subscr subscr
ls -l *.BIN
