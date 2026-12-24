#!/bin/sh
# Builds FORTH.BIN (the loader from ../big) and FORTH.BIG in card/HOMEBREW/.
# Needs gcc-sh-elf, binutils-sh-elf, libnewlib-sh-elf-dev, python3, and a cc that knows -m32 (gcc-multilib) for the dictionary.
# STREAM=1 makes the version that tests/run.sh uses for pForth's own tests, in tests/out/ instead.
set -e
cd "$(dirname "$0")"
S=../sdload; B=../big; C=core/csrc; OUT=card/HOMEBREW; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F="-mb -m4a-nofpu -mdiv=call-div1 -O2 -std=gnu17 -Wall -Wextra -Wno-unused-function -Wno-attributes -Wno-cast-function-type -ffunction-sections -fdata-sections"
# signed char: pForth is tested with that. No floating point: PF_SUPPORT_FP is not set
P="-fsigned-char -DNDEBUG -DPF_STATIC_DIC -DPF_EXTRA_HEADERS=100000 -DPF_EXTRA_CODE=600000 -DPF_USER_FILEIO=\"ex_pforth.h\" -DPF_USER_INC2=\"ex_pforth.h\" -I$C -Ihal -I$T"
HAL="hal/*.c"
if [ "$STREAM" ]; then OUT=tests/out; HAL="hal/ex_card.c hal/ex_edit.c hal/ex_guard.c hal/ex_main.c hal/ex_words.c tests/stream.c"; fi
mkdir -p $OUT
tools/mkdic.sh "$T/pfdicdat.h"
# not -mrenesas, unlike the small programs: the C library is built without it, and the two disagree about who keeps MACH and MACL
for f in $C/*.c $C/paging/*.c; do
	[ "$f" = $C/pf_main.c ] || sh-elf-gcc $F $P -w -c "$f" -o "$T/$(basename "$f" .c).o" &
done; wait
for f in $HAL; do sh-elf-gcc $F $P -I$S -c "$f" -o "$T/$(basename "$f" .c).o"; done
sh-elf-gcc $F -nostartfiles -T $B/big.ld -Wl,--gc-sections,-u,_big_main,--no-warn-rwx-segments,--defsym=__big_stack=0x20000 \
	$B/bighdr.S "$T"/*.o $S/sys.S -lc -lgcc -o "$T/forth.elf"
[ "$MAP" ] && sh-elf-nm -n "$T/forth.elf" > "$MAP"
sh-elf-objcopy -O binary "$T/forth.elf" "$T/forth.raw"
python3 $B/mkbig.py "$T/forth.raw" $OUT/FORTH.BIG
L="-mb -m4a-nofpu -mdiv=call-div1 -mrenesas -Os -fno-tree-loop-distribute-patterns -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function -I$S"
sh-elf-gcc $L -DNAME='"FORTH"' -T $S/sdboot.ld $B/bigload.c $B/run.S $S/sys.S -lgcc -o "$T/loader.elf"
sh-elf-objcopy -O binary "$T/loader.elf" $OUT/FORTH.BIN
ls -l $OUT/FORTH.BIN
