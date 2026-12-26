#!/bin/sh
# Builds RPN15.BIN (the loader from ../big) and RPN15.BIG in card/HOMEBREW/.
# TESTCLI=calccli (or calc16cli) builds that program of tests/ for the EX-word instead, in tests/out/sh4-NAME/.
# Needs gcc-sh-elf, binutils-sh-elf, libnewlib-sh-elf-dev and python3.
set -e
cd "$(dirname "$0")"
S=../sdload; B=../big; OUT=card/HOMEBREW; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F="-mb -m4a-nofpu -mdiv=call-div1 -O2 -std=gnu17 -Wall -Wextra -Wno-unused-function -Wno-attributes -ffunction-sections -fdata-sections"
SRC="core/*.c hal/*.c"
[ "$TESTCLI" ] && { OUT=tests/out/sh4-$TESTCLI; SRC="core/*.c hal/card.c tests/$TESTCLI.c"; F="$F -DSH4 -Itests -Wno-unused-parameter"; }
mkdir -p $OUT
# not -mrenesas, unlike the small programs: the C library is built without it, and the two disagree about who keeps MACH and MACL
for f in $SRC; do sh-elf-gcc $F -I$S -c "$f" -o "$T/$(basename "$f" .c).o" & done; wait
sh-elf-gcc $F -nostartfiles -T $B/big.ld -Wl,--gc-sections,-u,_big_main,--no-warn-rwx-segments,--defsym=__big_stack=0x10000 \
	$B/bighdr.S "$T"/*.o $S/sys.S -lc -lgcc -o "$T/rpn15.elf"
[ "$MAP" ] && sh-elf-nm -n "$T/rpn15.elf" > "$MAP"
sh-elf-objcopy -O binary "$T/rpn15.elf" "$T/rpn15.raw"
python3 $B/mkbig.py "$T/rpn15.raw" $OUT/RPN15.BIG
L="-mb -m4a-nofpu -mdiv=call-div1 -mrenesas -Os -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function -I$S"
sh-elf-gcc $L -DNAME='"RPN15"' -T $S/sdboot.ld $B/bigload.c $B/run.S $S/sys.S -lgcc -o "$T/loader.elf"
sh-elf-objcopy -O binary "$T/loader.elf" $OUT/RPN15.BIN
ls -l $OUT/RPN15.BIN $OUT/RPN15.BIG
