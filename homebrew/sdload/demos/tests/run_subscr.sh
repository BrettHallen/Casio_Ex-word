#!/bin/sh
# Runs SUBSCR.BIN in the SH-4 emulator against real OS code. Run ../build.sh first. Expected: every line "ok".
#   run_subscr.sh                    the XD-N4800 and XD-A4800 dumps in this repository
#   run_subscr.sh <dump> [<dump>..]  other dumps, e.g. the XD-B and XD-D ones from github.com/dictdump/dictdump
# Three runs a dump: small panel on at the start (played with the keys), off (played by touch), and no panel fitted. On firmware
# without the panel (XD-A4800) SUBSCR must not touch anything. Pictures of the panel go in sub_<firmware>_<run>/.
cd "$(dirname "$0")" && cc -O2 -w -o emu_subscr emu_subscr.c || exit 1
N=../../../../XD-N4800/NOR/C468_NOR.BIN; A=../../../../XD-A4800/NOR/C104_NOR.BIN; r=0
[ $# -gt 0 ] || set -- "$N" "$A"
for d; do
	id=$(dd if="$d" bs=1 skip=130956 count=4 2>/dev/null)          # 0x1ff8c
	for m in on off none; do o=sub_${id}_$m; mkdir -p "$o"; ./emu_subscr "$d" ../SUBSCR.BIN $m "$o" || r=1; done
done
[ $r = 0 ] && echo "all ok" || echo "SOMETHING FAILED"
exit $r
