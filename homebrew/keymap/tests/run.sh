#!/bin/sh
# Runs KEYMAP in a PC build and KEYMAP.BIN in the SH-4 emulator (both from ../../exzim/tests), compares every screen,
# and checks the KEYMAP.DAT they save. Run ../build.sh first. Expected: every frame "same", every check "ok".
cd "$(dirname "$0")" && X=../../exzim/tests
cc -O1 -g -DHOST -w -I../../sdload -fsanitize=address,undefined -o khost host_main.c && cc -O2 -w -o emu $X/emu_z.c || exit 1
rm -rf eframes frames card; mkdir -p eframes frames card/crd0/HOMEBREW
D=card/crd0/HOMEBREW/KEYMAP.DAT
REST='~S~U~N~L~R~A~B~P~Q~u~n~l~r'
ALL='~D''qwertyuiopasdfghjklzxcvbnm '$REST
t() {   # name, key script, "saved" / "none" / "noleft" / "pad" = what KEYMAP.DAT should be afterwards
	rm -f eframes/* frames/* $D; printf "$2" > script
	./emu ../KEYMAP.BIN < script 2>/dev/null | grep -v '^image'
	./khost < script > /dev/null || echo "PC build failed"
	for f in eframes/*.ppm; do cmp "$f" "frames/$(basename $f)" && echo "$1: $f same"; done
	python3 -I - "$1" "$3" $D eframes/KEYMAP.DAT <<'P'
import sys,os
name,want,*files=sys.argv[1:]
m=[75 if i==32 else i*2 for i in range(43)]
if want=='noleft': m[33]=255
if want=='pad': m[26]=96
for f in files:
    got=open(f,'rb').read() if os.path.exists(f) else None
    print(name+':',f,'ok' if got==(None if want=='none' else bytes(m)) else 'WRONG %r'%got)
P
}
t "all keys"      "~F\n~F${ALL}~F\n~F " saved
t "skip and back" "\n~Dqq~Fwe~D~Dwertyuiopasdfghjklzxcvbnm ~S~U~N\n~R~A~B~P~Q~u~n~l~r~D~r\n " noleft
t "touch pad"     "\n~D~Oqwertyuiopasdfghjklzxcvbnm~F~O~O$REST~F\n~F " pad
t "don't save"    "\n${ALL}a~B" none
t "idle"          "\n~Dqwe~T" none
rm -f script
