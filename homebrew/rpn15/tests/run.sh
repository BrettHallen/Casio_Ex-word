#!/bin/sh
# All tests of RPN15. Usage: tests/run.sh [C468_NOR.BIN [JRPN folder [SN16C folder]]]. Every line should start with "ok" or say "0 wrong". Under a minute.
# Needs what ../build.sh needs, a C compiler for the PC, and python3 with mpmath (and pillow for the pictures).
# With a copy of github.com/zathras/jrpn it also runs the published programs in there; three of those are known to differ, see the README.
# With a copy of github.com/GigaRip/SN16C it also compares the 16C with recordings of the real 16C's firmware and with the examples of its handbook.
cd "$(dirname "$0")" || exit 1
export N4800="${1:-$PWD/../../../XD-N4800/NOR/C468_NOR.BIN}"; J=$2; G=$3
rm -rf out; mkdir -p out
cc -std=gnu17 -O1 -g -fsanitize=address,undefined -Wall -Wextra ../core/*.c calccli.c -o out/calccli || exit 1
cc -std=gnu17 -O1 -g -fsanitize=address,undefined -Wall -Wextra ../core/*.c calc16cli.c -o out/calc16cli || exit 1
cc -std=gnu17 -O1 -g -fsanitize=address,undefined -Wall -Wextra -DFIRMWARE_TEST ../core/*.c firmware16.c -o out/fw16 || exit 1
cc -std=gnu17 -O2 ../core/num.c numcli.c -o out/numcli || exit 1
cc -O2 -w -o out/emu emu.c || exit 1
{ MAP=tests/out/map ../build.sh && TESTCLI=calccli ../build.sh && TESTCLI=calc16cli ../build.sh; } >out/build.txt 2>&1 || { cat out/build.txt; exit 1; }
cp ../../hbl/HBL.BIN out/SDBOOT.BIN
R=$PWD/../card/RPN15; K=$PWD/KEYMAP.DAT
python3 numtest.py out/numcli 5 >out/num.txt & python3 numtest.py out/numcli 6 >out/num2.txt & python3 -I files.py out/calccli "$R" >out/files.txt &
[ "$J" ] && python3 -I published.py out/calccli "$J" >out/published.txt &
[ "$G" ] && out/fw16 "$G"/SN16CTests/Fixtures/*.txt >out/firmware16.txt &
python3 -I engine16.py out/calc16cli "$R" out/engine16.cmd ${G:+"$G"} >out/engine16.txt
python3 engine.py out/calccli out/engine.cmd >out/engine.txt
{ cat out/engine.cmd; echo 'load AREA.15c'; echo 'press 42 8 6 0 36 1 42 12'; echo run; echo s; echo 'load FACTORS.15c'; echo 'press 9 9 9 9 9 9 7 42 11'; echo run; echo s; } >out/sh4.cmd
./sh4.sh "$PWD/out/calccli" out/sh4.cmd "$R"/*.15c >out/sh4.txt &
{ cat out/engine16.cmd; for i in 'BITS 1 14' 'GCD 5 2 36 6'; do set -- $i; f=$1; shift; echo "load $f.16c"; echo "press 23 8 42 44 $* 21 11"; echo run; echo d; echo s; echo list; done
  echo 'load DEMO.16c'; for i in '21 11' '0 31' '3 0 31' '1 2 31' '24 3 2 42 44 42 3 1 9 2 36 1 6 8 36 3 7 36 2 0 0 21 12' '2 0 21 13' 31 31 '21 15' '4 8 21 16' '5 0 21 16'; do echo "press $i"; echo watch; done; } >out/sh4-16.cmd
./sh4.sh "$PWD/out/calc16cli" out/sh4-16.cmd "$R"/*.16c >out/sh4-16.txt &

./play.sh keys & ./play.sh write & ./play.sh stop & ./play.sh enter & ./play.sh moon "$K" "$R"/*.16c & ./play.sh nomap "$R/AREA.15c" & PANEL_ON=1 ./play.sh ttest & wait
{ ./play.sh mode16 "$K" "$R"/*.1*; c=$PWD/out/play/mode16/card; ./play.sh mode16b "$K" "$c/STATE.DAT" "$c/STATE16.DAT"; } &
./play.sh touch "$K" "$R"/*.15c & PANEL_ON=1 SCRIPT=touch ./play.sh paneltouch "$K" "$R"/*.15c & NOMAIN=1 SCRIPT=nocard ./play.sh nomain & ./play.sh samples "$K" "$R"/*.15c & NOFOLDER=1 SCRIPT=nocard ./play.sh nofolder & FULL=write SCRIPT=nocard ./play.sh full & LAUNCHER=1 ./play.sh launcher &
{ ./play.sh state1; ./play.sh state2 "$K" "$PWD/out/play/state1/card/STATE.DAT"; head -c 9000 out/play/state1/card/STATE.DAT >out/STATE.DAT; SCRIPT=state2 ./play.sh state3 "$K" "$PWD/out/STATE.DAT"; } & wait
for f in num num2 files engine published sh4 firmware16 engine16 sh4-16; do [ -f out/$f.txt ] && sed "s/^/$f: /" out/$f.txt; done
ok() {   # name, then texts that must be in the log
	n=$1; shift; l=out/play/$n/log; bad=
	for w; do grep -qaF -- "$w" $l || bad="$bad [$w]"; done
	[ $n = launcher ] || { grep -qa "RAM changed: 0,.*interrupts on" $l && grep -qa "returned -2" $l; } || bad="$bad [did not end well]"
	if [ "$bad" ]; then echo "FAIL $n: missing$bad"; else echo "ok   $n"; fi
}
ok keys '[ 50.0000]' '[ 0.5000]' '[ 0.7071]' '[ Error 0]' '[ 9.9999  99]' '[ Error 4]' '[ 3.1416]' '[ 2000000000]' USER '1:>0'
ok write '[005- 43 32]' '[ 28.2743]' '[ 50.2655]' 'card: CIRCLE.15c 214'
ok stop '[ 3.]' '[ 6.]' '[   running]' '[ 9,'
ok samples '[ 0.7391]' '[ 0.3415]' '[ 29.0000]' '[ 5.0000]' '[-2.0000]' 'Im X 2.0000'
ok state1 'STATE.DAT'
ok state2 '[ 7.0000] ' 'Y 5.0000 '
ok state3 '[ 0.0000] '
ok touch '[ 56.0000]' 'f _' '[ 7.0000]' '[ 8.0000]' '[ 9.0000]' '[ 78]' PRGM '[001-' 'Prime factors' 'chip off'; ok nomain '[ 5.0000]' 'main screen: 0 commands'
ok paneltouch "chip off";ok enter '12.0000 |Y 12.0000' 'WINDOW'; ok ttest "[ 127.0000]" "[ 7.0000]" "OS state back"; ok nomap; ok nofolder '[ 5.0000]'; ok full '[ 5.0000]'; ok launcher '[ 5.0000]'
ok mode16 '2'"'"'s compl  16 bits' '[ FFFFFEFF .h]' '[     -257 d]' '[ 01111111 .b.]' '[  2-64-0000]' '[ 4.500000 10]' '[ 003-    20]' '[       90 h]' '[       78 h]' '[       F7 h]' 'card: SQUARE.16c' 'card: STATE16.DAT'
ok moon '[ 500.0 ' '[-50.0 ' '[ 447.5 ' '[     600d h]' '[ 12128606 h]'
ok mode16b '[       F7 h]' '[ 5.0000]' '[        7 h]'
