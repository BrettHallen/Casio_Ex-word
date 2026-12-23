#!/bin/sh
# Build EXPLR.BIN (read-only) and EXPLRCP.BIN (adds copy-to-card). Ubuntu: apt install gcc-sh-elf binutils-sh-elf.
# lcd.h, colors.h, font8x12.h, sys.S, sysseek.S and sdboot.ld are copies from ../sdload (same as ../hbl).
set -e
cd "$(dirname "$0")"
F="-mb -m4a-nofpu -mrenesas -Os -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function"
sh-elf-gcc $F -c sys.S -o sys.o
sh-elf-gcc $F -c sysseek.S -o sysseek.o
b() {	# b <output> [extra flags]
	sh-elf-gcc $F $2 -c explr.c -o $1.o
	sh-elf-gcc $F -T sdboot.ld $1.o sys.o sysseek.o -lgcc -o $1.elf
	sh-elf-objcopy -O binary $1.elf $(echo $1 | tr a-z A-Z).BIN
}
b explr
b explrcp -DEXPLR_COPY
for f in EXPLR.BIN EXPLRCP.BIN; do s=$(wc -c < $f); [ $s -le 18432 ] || { echo "$f too big ($s): must end below the 0x74005000 scratch area"; exit 1; }; done
ls -l EXPLR.BIN EXPLRCP.BIN
