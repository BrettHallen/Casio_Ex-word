#!/bin/sh
# Plays session.txt through the PC build and through EXZIM.BIN in the SH-4 emulator, then compares screens.
# After that compares the game text with dfrotz (apt install frotz). Run ../build.sh first.
# Expected: every frame "same"; ZORK3 matches to the end; ZORK1/ZORK2 match until a random event (thief, wizard).
cd "$(dirname "$0")" && rm -rf eframes frames card && mkdir -p eframes frames card/crd0/GAMES card/crd0/HOMEBREW && cp ../sdcard/GAMES/ZORK?.Z3 card/crd0/GAMES/
cc -O1 -g -DHOST -w -DHEAPSZ="(0x7800-$(wc -c < ../EXZIM.BIN))" -fsanitize=address,undefined -o zhost host_main.c && cc -O2 -w -o emu emu_z.c || exit 1
G=card/crd0/GAMES; K=card/crd0/HOMEBREW/KEYMAP.DAT
both() {   # name, script file, extra files on the emulator's card
	n=$1 s=$2; shift 2; rm -f eframes/* frames/*
	./emu ../EXZIM.BIN $G/ZORK1.Z3 $G/ZORK2.Z3 $G/ZORK3.Z3 "$@" < $s 2>/dev/null
	ZSTAT=1 ./zhost < $s 2>&1 >/dev/null | tail -3
	for f in eframes/*.ppm; do cmp "$f" "frames/$(basename $f)" && echo "$n: $f same"; done
}
printf '~F~F ' > nomap.txt; both "no key map" nomap.txt
python3 -I -c "import sys; sys.stdout.buffer.write(bytes(i*2 for i in range(32))+b'K')" > $G/ZKEYS.DAT
printf '~F~N~N~N~F\n' > zkeys.txt; both "old ZKEYS.DAT" zkeys.txt $G/ZKEYS.DAT; rm $G/ZKEYS.DAT
python3 -I -c "import sys; sys.stdout.buffer.write(bytes(75 if i==32 else i*2 for i in range(43)))" > $K
printf '~Z~Z~Z~Z~Z~F ' > wrongmap.txt; both "wrong key map" wrongmap.txt $K
python3 -I -c "import sys; sys.stdout.buffer.write(bytes(96 if i==26 else 75 if i==32 else i*2 for i in range(43)))" > $K
printf '\nopen~Omailbox\n~Fread~Oleaflet\n~F~T~u\n~F' > pad.txt; both "pad as space, left cursor keys" pad.txt $K
python3 -I -c "import sys; sys.stdout.buffer.write(bytes(75 if i==32 else i*2 for i in range(43)))" > $K
both "game" session.txt $K
for i in 1 2 3; do python3 -I cmp.py $G/ZORK$i.Z3 $((i-1)) z$i; done
rm -f pad.txt nomap.txt zkeys.txt wrongmap.txt
