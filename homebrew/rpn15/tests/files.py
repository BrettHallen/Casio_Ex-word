#!/usr/bin/env python3
"""Program files: other people's formats, broken files, and write + read back.  python3 -I files.py CALCCLI [folder with .15c files]"""
import glob, os, random, subprocess, sys, tempfile
cli = sys.argv[1]; tmp = tempfile.mkdtemp(); bad = 0; count = 0
def cli_run(lines):
    r = subprocess.run([cli], input='\n'.join(lines).encode(), capture_output=True, timeout=60)
    if r.returncode or r.stderr: sys.exit('crashed: ' + r.stderr.decode()[:2000])
    return r.stdout.decode('latin-1').split('\n')
def check(what, ok, more=''):
    global bad, count
    count += 1
    if not ok: bad += 1; print('BAD', what, more)
def listing(data):
    f = os.path.join(tmp, 'a.15c'); open(f, 'wb').write(data)
    out = cli_run([f'load {f}', 'list']); return out[0], [l[5:] for l in out if l.startswith('list')]
braces = '#T:Area\n#L-1:go\n\n   000 {             } \n   001 {    42 21 11 } f LBL A\n   002 {       43 11 } g x²\n   003 {       43 26 } g π\n   004 {          20 } ×\n   005 {    44 48  3 } STO .3\n   006 {       44 11 u } STO A\n   007 {       43 32 } g RTN\n'
_, want = listing(braces.encode())
check('names', [w.split('|')[1] for w in want] == ['LBL A', 'x\xfd', '\xe3', '\5', 'STO .3', 'STO A u', 'RTN'], want)
for enc, bom in ('utf-8', b'\xef\xbb\xbf'), ('utf-16-le', b'\xff\xfe'), ('utf-16-be', b'\xfe\xff'), ('utf-16-le', b''): check(enc, listing(bom + braces.replace('\n', '\r\n').encode(enc))[1] == want)
check('last line without an end', listing(braces.rstrip().encode())[1] == want)
check('.3', listing(braces.replace('48  3', '.3').encode())[1] == want); check(',3', listing(braces.replace('48  3', ' ,3').encode())[1] == want)
table = '| Step | Key | Code |\n|---+---+---|\n| 001 | LBL A | 42,21,11 |\n| 002 | x^2 | 43 11 |\n| 003 | pi | 43 26 |\n| 004 | x | 20 |\n| 005 | STO .3 | 44,.3 |\n| 006 | STO A | u,44,11 |\n| 007 | RTN | 43 32 |\n'
check('table', listing(table.encode())[1] == want, listing(table.encode()))
manual = '001-42,21,11 f LBL A\n002-   43 11 x^2\n003-   43 26\n004-      20\n005-  44  .3 STO .3\n006-44 11 u\n007-   43 32\n'
check('manual', [l for l in listing(manual.encode())[1]][:5] == want[:5], listing(manual.encode()))
for what, text, line in ('gap', braces.replace('003 {', '004 {'), 7), ('no such key', braces.replace('43 26', '43 27'), 7), ('incomplete', braces.replace('42 21 11', '   42 21'), 5), ('empty', '', -1), ('prose', 'Hello\nthere', -1):
    r = listing(text.encode()); check(what, r[0] == f'load|{line}|0' and not r[1], r)
check('1000 lines', listing(''.join(f'{i:03d} {{ 40 }}\n' for i in range(1, 1000)).encode() + b'1000 { 40 }\n')[0].startswith('load|0|999'))
files = sorted(f for f in glob.glob((sys.argv[2] if len(sys.argv) > 2 else tmp) + '/**/*', recursive=True) if f.lower().endswith('.15c')) + [os.path.join(tmp, 'a.15c')]
for f in files:
    g = os.path.join(tmp, 'b.15c'); out = cli_run([f'load {f}', 'list', 'doc', f'export {g}', 'reset', f'load {g}', 'list', 'doc'])
    n = [i for i, l in enumerate(out) if l.startswith('load|')]; e = [i for i, l in enumerate(out) if l.startswith('export|')][0]
    check(os.path.basename(f), out[0].startswith('load|0|') and out[1:e] == out[n[1] + 1:-1] and not any('?' in l.split('|')[-1] and '|F?' not in l and l.startswith('list') for l in out), out[:1])
random.seed(1); lines = []
for i in range(300):
    d = bytearray(open(random.choice(files), 'rb').read())
    for _ in range(random.randint(1, 30)): d[random.randrange(len(d))] = random.randrange(256)
    f = os.path.join(tmp, f'z{i}'); open(f, 'wb').write(d[:random.randint(1, len(d))]); lines += [f'load {f}', 'doc', 'list']
cli_run(lines); check('damaged files', True)
print(count - bad, 'right,', bad, 'wrong'); sys.exit(bad > 0)
