#!/bin/sh
# Build EXZIM.BIN (Ubuntu: apt install gcc-sh-elf binutils-sh-elf). lcd.h, colors.h, font8x12.h, sys.S, sysseek.S are copies from ../sdload.
# keymap.h comes from ../keymap, oswake.h and subscr.h from ../sdload.
set -e
cd "$(dirname "$0")"
# The second line is only there to make the program smaller, because every byte comes out of the running game's memory.
# -mrelax shortens calls at link time. It needs -fno-jump-tables: with this assembler it leaves the tables of switches empty.
# It can also break a call without a word, which is why tests/check_calls.py looks at every one. After any change to these flags, run tests/run.sh.
F="-mb -m4a-nofpu -mrenesas -Os -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function"
F="$F -mrelax -fno-jump-tables -frename-registers -fno-gcse -fno-move-loop-invariants -fno-tree-coalesce-vars -fno-guess-branch-probability -fno-branch-count-reg -fno-tree-forwprop -fno-if-conversion2 -fno-tree-tail-merge -fno-caller-saves -fno-schedule-insns2"
for f in sys sysseek; do sh-elf-gcc $F -c $f.S -o $f.o; done
sh-elf-gcc $F -c exzim.c -o exzim.o
if sh-elf-objdump -r exzim.o | grep -q SWITCH; then echo "jump tables in exzim.o: see above"; exit 1; fi
sh-elf-gcc $F -T exzim.ld exzim.o sys.o sysseek.o -lgcc -o exzim.elf
python3 -I tests/check_calls.py exzim.elf
sh-elf-objcopy -O binary exzim.elf EXZIM.BIN
sh-elf-nm exzim.elf | grep _heap
ls -l EXZIM.BIN
