#!/bin/sh
# Build NDUMP/ndump.d01 (Ubuntu: apt install gcc-sh-elf binutils-sh-elf). Screen code, sys.S and plugin.ld come from ../sdload.
# -mdiv=call-div1: the divide routine gcc picks by default for this CPU is missing from Ubuntu's libgcc.
set -e
cd "$(dirname "$0")"
S=../sdload
F="-mb -m4a-nofpu -mdiv=call-div1 -mrenesas -O2 -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function -I$S"
sh-elf-gcc $F -T $S/plugin.ld start.S ndump.c $S/sys.S -lgcc -o ndump.elf
sh-elf-objcopy -O binary -j .header -j .text ndump.elf NDUMP/ndump.d01
rm ndump.elf
ls -l NDUMP/ndump.d01
