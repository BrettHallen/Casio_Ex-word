#!/bin/sh
# Build NDUMP/ndump.d01 (Ubuntu: apt install gcc-sh-elf binutils-sh-elf). The font and plugin.ld come from ../sdload.
# -m3: DATAPLUS 4 has an SH-3 class CPU. Don't change it to -m4a.
set -e
cd "$(dirname "$0")"
sh-elf-gcc -mb -m3 -mrenesas -O2 -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra \
	-T ../sdload/plugin.ld start.S ndump.c -lgcc -o ndump.elf
sh-elf-objcopy -O binary -j .header -j .text ndump.elf NDUMP/ndump.d01
rm ndump.elf
ls -l NDUMP/ndump.d01
