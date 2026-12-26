#!/bin/sh
# Does the EX-word's processor get the same answers as the PC? Gives both the same commands. sh4.sh CALCCLI COMMANDS [program files]
cd "$(dirname "$0")" || exit 1
export N4800="${N4800:-$PWD/../../../XD-N4800/NOR/C468_NOR.BIN}"
cli=$1; b=../sh4-$(basename "$1"); in=$2; shift 2; d=$PWD/out/run-$(basename "$cli"); rm -rf "$d"; mkdir -p "$d/eframes" "$d/pc"
cp "$in" "$d/IN.TXT"; for f; do cp "$f" "$d/pc/"; done
(cd "$d/pc" && "$cli" <../IN.TXT >../pc.txt)
cd "$d" && MAX=2000 "$OLDPWD/out/emu" $b/RPN15.BIN $b/RPN15.BIG "$d/IN.TXT" "$@" </dev/null >log 2>&1
grep "stack used\|TOO LONG\|OUTSIDE\|OP " log
cmp pc.txt card/OUT.TXT && echo "ok   the same $(wc -l <pc.txt) lines on the PC and on the SH-4"
