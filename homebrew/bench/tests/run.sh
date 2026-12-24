#!/bin/sh
# Runs BENCH.BIN in an SH-4 emulator whose CPU, clock and card speeds are known, and checks the numbers it reports against them.
# Run ../build.sh first. Every line should start with "ok". Takes about a minute. Uses the two NOR dumps in this repository if they
# are there. Each case below runs by itself, a few at a time; pictures, files and logs end up in out/<case>/.
cd "$(dirname "$0")" || exit 1
CASES="slow fast slowcard append upgrade csvfull cutbak nocard full badcard noseek noclock fastclock unknown other speedchange norepeat dumpA dumpN"
if [ -z "$1" ]; then
	cc -O2 -w -o emu emu_bench.c || exit 1
	rm -rf out; mkdir out
	./run.sh slow > out/slow.txt 2>&1                     # others compare with this one
	echo $CASES | tr ' ' '\n' | grep -v '^slow$' | xargs -P 4 -I{} sh -c './run.sh {} > out/{}.txt 2>&1'
	for c in $CASES; do cat out/$c.txt; done
	if cat out/*.txt | grep -qv '^ok\|^skip'; then echo "SOMETHING FAILED"; exit 1; fi
	echo "all ok"; exit 0
fi
n=$1; d=out/$1; mkdir -p "$d"
col() { python3 -I -c 'import csv,sys; r=list(csv.DictReader(open(sys.argv[1],newline="")))[-1]; assert None not in r; print(r[sys.argv[2]])' "$1" "$2" 2>/dev/null || echo "no result"; }
r() {   # settings for the emulator
	env "$@" ./emu ../BENCH.BIN "$d" > "$d/log" 2>&1
	if grep -q "^returned -2" "$d/log" && ! grep -q STOP "$d/log"; then echo "ok   $n: ran and returned"; else echo "FAIL $n"; cat "$d/log"; fi
}
near() {   # column, expected, tolerance in percent
	v=$(col "$d/BENCH.CSV" "$1")
	if python3 -I -c "import sys; sys.exit(abs(float('$v')-$2)>$2*$3/100)" 2>/dev/null; then echo "ok      $1 = $v (expected $2)"; else echo "FAIL    $1 = $v, expected $2"; fi
}
score() {   # do the scores in every line match the results in it, worked out here in floating point?
	python3 -I - "$d/BENCH.CSV" <<'EOF'
import csv, math, sys
ref = dict(sieve_runs_s=230, crc32_kb_s=725, muldiv_1000_s=625.3, ram_read_mb_s=31.5, ram_write_mb_s=55.3, flash_read_mb_s=7.7,
           fill_fps=22, text_chars_s=18496, card_write_kb_s=1057, card_read_kb_s=1993.5, card_small_reads_s=1412.5)
k = list(ref); groups = dict(score_cpu=(k[:3], .4), score_memory=(k[3:6], .2), score_screen=(k[6:8], .3), score_card=(k[8:], .1))
for n, r in enumerate(csv.DictReader(open(sys.argv[1], newline='')), 1):
    total, want = 0, {}
    for g, (cols, w) in groups.items():
        try: m = sum(math.log(float(r[c]) / ref[c]) for c in cols) / len(cols)
        except (ValueError, TypeError): m = None
        want[g] = m; total = None if m is None or total is None else total + w * m
    want['score'] = total
    for g, m in want.items():
        got = r[g]; ok = got == '' if m is None else got != '' and abs(int(got) - 100 * math.exp(m)) <= .6 + .0001 * 100 * math.exp(m)
        if not ok: print('FAIL    line %d: %s = %s, expected %s' % (n, g, got, m if m is None else 100 * math.exp(m)))
    print('ok      line %d: scores %s' % (n, ' '.join(r[g] or '-' for g in ['score', *groups])))
EOF
}
is() { v=$(col "$d/BENCH.CSV" "$1"); if [ "$v" = "$2" ]; then echo "ok      $1 = '$v'"; else echo "FAIL    $1 = '$v', expected '$2'"; fi; }
none() { if [ -e "$d/$1" ]; then echo "FAIL    $1 is there"; else echo "ok      no $1"; fi; }
same() { if cmp -s "$d/BENCH.CSV" "$1"; then echo "ok      old file untouched"; else echo "FAIL    old file changed"; fi; }

case $n in
slow)
	r HZ=20000000 CARD_W=300 CARD_R=1000 SEEK_MS=4
	near clock_mhz 20 1; near card_write_kb_s 300 4; near card_read_kb_s 1000 2; near card_small_reads_s 222 2
	is model XD-A4800; is ram_mb 16; is clock_set_mhz 49.2; score; none BENCH.TMP; none BENCH.BAK ;;
fast)      # the CPU's real top speed; everything the CPU does has to go up as much as the clock
	r HZ=98304000 CARD_W=1500 CARD_R=4000 SEEK_MS=1 ID=C468 RAM_MB=8
	near clock_mhz 98.3 1; near card_write_kb_s 1500 5; near card_read_kb_s 4000 2; near card_small_reads_s 889 2
	is model XD-N4800; is ram_mb 8; score
	for c in sieve_runs_s crc32_kb_s muldiv_1000_s cache_copy_mb_s ram_read_mb_s ram_write_mb_s flash_read_mb_s fill_fps fill_nowait_fps text_chars_s; do
		near $c "$(python3 -I -c "print(round($(col out/slow/BENCH.CSV $c)*4.9152,1))")" 3
	done ;;
slowcard)  r CARD_W=10 CARD_R=20 SEEK_MS=300; near card_write_kb_s 10 5; near card_read_kb_s 20 3; near card_small_reads_s 3.1 5 ;;
append)    # adds a line and leaves the old ones alone
	r CSV=out/slow/BENCH.CSV ID=C425; is model XD-D4850
	if [ "$(head -2 $d/BENCH.CSV)" = "$(cat out/slow/BENCH.CSV)" ] && [ "$(wc -l < $d/BENCH.CSV)" = 3 ]; then echo "ok      old lines kept"; else echo "FAIL    old lines"; fi ;;
upgrade)   # a file from BENCH 1.0: the first real run, a line without card results, one with whole numbers as a spreadsheet saves them
	cat v1_0.csv > $d/old.csv; r CSV=$d/old.csv ID=C425; score; is model XD-D4850; cut -d, -f1-3,9- $d/BENCH.CSV | head -4 | cmp -s - $d/old.csv && echo "ok      old results unchanged" || echo "FAIL    old results changed"
	[ "$(sed -n 2p $d/BENCH.CSV | cut -d, -f4-8)" = 100,100,100,100,100 ] && echo "ok      the reference run scores 100" || echo "FAIL    reference"
	cp $d/BENCH.CSV $d/new.csv; r CSV=$d/new.csv; head -5 $d/BENCH.CSV | cmp -s - $d/new.csv && echo "ok      only converted once" || echo "FAIL    converted twice" ;;
csvfull)   python3 -I -c "print('x'*15800)" > $d/full.csv; r CSV=$d/full.csv; same $d/full.csv ;;
cutbak)    r CSV=out/slow/BENCH.CSV MODE=cutbak; same out/slow/BENCH.CSV ;;
nocard)    r MODE=nocard; none BENCH.CSV ;;
full)      r MODE=full; is card_write_kb_s ""; is card_read_kb_s ""; score; none BENCH.TMP ;;
badcard)   r MODE=badcard; is card_read_kb_s ""; none BENCH.TMP ;;
noseek)    r MODE=noseek; is card_small_reads_s ""; near card_read_kb_s 1000 2 ;;
noclock)   r MODE=noclock; none BENCH.CSV ;;
fastclock) r MODE=fastclock; none BENCH.CSV ;;
unknown)   r ID=C999; is model "unknown model"; is firmware C999; near clock_mhz 8 1 ;;
other)     r MODE=other; is firmware "????"; is ram_read_mb_s ""; is flash_read_mb_s ""; is clock_set_mhz ""; near clock_mhz 8 1 ;;
speedchange) r MODE=speedchange; is frqcr_end 0x8F001103 ;;
norepeat)  r MODE=norepeat; is ram_mb "" ;;
dumpA|dumpN)
	f=../../../XD-A4800/NOR/C104_NOR.BIN; [ $n = dumpA ] || f=../../../XD-N4800/NOR/C468_NOR.BIN
	[ -f $f ] || { echo "skip $n: no $f"; exit 0; }
	r DUMP=$f; near clock_mhz 8 1 ;;
*) echo "no such case: $n" ;;
esac
