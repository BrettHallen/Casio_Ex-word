#!/bin/sh
# Builds GWBASIC.BIN (the loader from ../big) and GWBASIC.BIG in card/HOMEBREW/.
# Needs gcc-sh-elf, binutils-sh-elf, libnewlib-sh-elf-dev and python3.
# STREAM=1 makes the version that tests/run.sh uses for the recorded sessions, in tests/out/ instead.
set -e
cd "$(dirname "$0")"
S=../sdload; B=../big; OUT=card/HOMEBREW; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F="-mb -m4a-nofpu -mdiv=call-div1 -O2 -std=gnu17 -Wall -Wextra -Wno-unused-function -Wno-attributes -ffunction-sections -fdata-sections"
X=
if [ "$STREAM" ]; then OUT=tests/out; X=tests/stream.c; F="$F -DSTREAM"; fi
mkdir -p $OUT
# not -mrenesas, unlike the small programs: the C library is built without it, and the two disagree about who keeps MACH and MACL
for f in core/*.c; do sh-elf-gcc $F -c "$f" -o "$T/$(basename "$f" .c).o" & done; wait
for f in hal/*.c $X; do sh-elf-gcc $F -I$S -Ihal -c "$f" -o "$T/$(basename "$f" .c).o"; done
sh-elf-gcc $F -nostartfiles -T $B/big.ld -Wl,--gc-sections,-u,_big_main,--no-warn-rwx-segments,--defsym=__big_stack=0x40000 \
	$B/bighdr.S "$T"/*.o $S/sys.S -lc -lgcc -o "$T/gwbasic.elf"
[ "$MAP" ] && sh-elf-nm -n "$T/gwbasic.elf" > "$MAP"
sh-elf-objcopy -O binary "$T/gwbasic.elf" "$T/gwbasic.raw"
python3 $B/mkbig.py "$T/gwbasic.raw" $OUT/GWBASIC.BIG
L="-mb -m4a-nofpu -mdiv=call-div1 -mrenesas -Os -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function -I$S"
sh-elf-gcc $L -DNAME='"GWBASIC"' -T $S/sdboot.ld $B/bigload.c $B/run.S $S/sys.S -lgcc -o "$T/loader.elf"
sh-elf-objcopy -O binary "$T/loader.elf" $OUT/GWBASIC.BIN
ls -l $OUT/GWBASIC.BIN
