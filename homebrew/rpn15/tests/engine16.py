#!/usr/bin/env python3
"""The 16C's whole numbers against Python's, at every word size and in all three modes; then the example programs; then, given a copy of
github.com/GigaRip/SN16C, the worked examples of the HP-16C owner's handbook that it lists.
python3 -I engine16.py CALC16CLI CARDFOLDER FILE-FOR-COMMANDS [SN16C folder]"""
import random, re, subprocess, sys
cli, card, cmdfile = sys.argv[1:4]; random.seed(16); bad = good = 0
def talk(lines):
    r = subprocess.run([cli], input='\n'.join(lines).encode(), capture_output=True, timeout=300)
    if r.returncode or r.stderr: sys.exit('crashed: ' + r.stderr.decode()[:2000])
    return [l for l in r.stdout.decode('latin-1').split('\n') if l]
def check(what, got, want):
    global bad, good
    if got == want: good += 1
    else:
        bad += 1
        if bad < 15: print('BAD', what, 'got', got, 'want', want)
def digits(v): return ' '.join(c if c <= '9' else str('ABCDEF'.index(c) + 11) for c in '%X' % v)
OPS = {'+': '40', '-': '30', '*': '20', '/': '10', 'RMD': '42 9', 'AND': '42 20', 'OR': '42 40', 'XOR': '42 10', 'DBL*': '43 20', 'DBL/': '43 10', 'DBLR': '43 9', 'NOT': '42 30', 'CHS': '49', 'ABS': '43 8', 'SQRT': '43 25',
    '#B': '43 7', 'LJ': '43 11', 'SL': '42 11', 'SR': '42 12', 'ASR': '43 12', 'RL': '42 13', 'RR': '42 14', 'RLC': '43 13', 'RRC': '43 14', 'RLn': '42 15', 'RRn': '42 16', 'RLCn': '43 15', 'RRCn': '43 16',
    'SB': '42 4', 'CB': '42 5', 'MASKL': '42 7', 'MASKR': '42 8'}
def expect(op, mode, ws, x, y, z, c):
    """(error) or (x, carry or None, range or None[, y])"""
    m = (1 << ws) - 1; top = 1 << ws - 1
    def val(v, w=ws):
        if mode == 0 or not v >> w - 1 & 1: return v
        return v - (1 << w) + (mode == 1)
    def rep(v, neg0=False): return (v if v >= 0 and not neg0 else v + m + (mode == 2)) & m
    neg = lambda v: mode != 0 and bool(v & top)
    lo, hi = (0, m) if mode == 0 else (-(top - 1) - (mode == 2), top - 1)
    X, Y = val(x), val(y)
    def rot(v, n, left, carry):
        w = ws + carry; v |= c << ws if carry else 0; n %= w
        r = (v << n | v >> w - n) if left else (v >> n | v << w - n)
        r &= (1 << w) - 1
        return r
    if op == '+':
        s = x + y; k = s >> ws; s &= m
        if mode == 1 and k: s = s + 1 & m
        return s, k, bool(k) if mode == 0 else neg(x) == neg(y) != neg(s)
    if op == '-':
        s = y - x; k = s < 0; s &= m
        if mode == 1 and k: s = s - 1 & m
        return s, k, k if mode == 0 else neg(y) != neg(x) and neg(s) != neg(y)
    if op == '*':
        p = X * Y; n = neg(x) != neg(y)
        if lo <= p <= hi: return rep(p, mode == 1 and n and p == 0) if not (mode == 1 and n and p == 0) else m, None, False
        if mode == 0: return p & m, None, True
        return ((abs(p) & top - 1 ^ (top - 1 if n and mode == 1 else 0)) | (top if n else 0) if mode == 1 or not n else (p & top - 1 | top)), None, True
    if op in ('/', 'RMD'):
        if X == 0: return 'Error 0'
        q, r = divmod(abs(Y), abs(X)); n = neg(x) != neg(y)
        if op == 'RMD': return (m if r == 0 and mode == 1 and neg(y) else rep(-r if neg(y) else r)), None, None
        q = -q if n else q
        return (m if q == 0 and n and mode == 1 else rep(q)), r != 0, q > hi
    if op == 'DBL*':
        p = X * Y; n = neg(x) != neg(y); full = (1 << 2 * ws) - 1
        if p < 0: p += full + (mode == 2)
        elif p == 0 and n and mode == 1: p = full
        return p >> ws, None, False, p & m
    if op in ('DBL/', 'DBLR'):
        if X == 0: return 'Error 0'
        d = y << ws | z; v = val(d, 2 * ws); n = neg(x) != neg(y)
        q, r = divmod(abs(v), abs(X))
        if q >> 64: return 'Error 0'
        if op == 'DBLR': return (m if r == 0 and mode == 1 and neg(y) else rep(-r if neg(y) else r)), None, None
        q = -q if n else q
        if not lo <= q <= hi: return 'Error 0'
        return (m if q == 0 and n and mode == 1 else rep(q)), r != 0, False
    if op == 'AND': return x & y, None, None
    if op == 'OR': return x | y, None, None
    if op == 'XOR': return x ^ y, None, None
    if op == 'NOT': return x ^ m, None, None
    if op == 'CHS': return (x ^ m, None, False) if mode == 1 else (-x & m, None, x == top if mode == 2 else x != 0)
    if op == 'ABS': return rep(abs(X)), None, mode == 2 and x == top
    if op == '#B': return bin(x).count('1') & m, None, None
    if op == 'SQRT':
        if X < 0: return 'Error 0'
        if X == 0: return x, False, None
        r = int(X ** .5) + 2
        while r * r > X: r -= 1
        return r, r * r != X, None
    if op == 'LJ':
        n = ws - x.bit_length() if x else 0
        return n & m, None, None, x << n & m
    if op == 'SL': return x << 1 & m, x >> ws - 1, None
    if op == 'SR': return x >> 1, x & 1, None
    if op == 'ASR': return x >> 1 | (x & top if mode else 0), x & 1, None
    if op in ('RL', 'RR', 'RLC', 'RRC'):
        r = rot(x, 1, op[1] == 'L', len(op) == 3)
        return r & m, (r >> ws if len(op) == 3 else r & 1 if op == 'RL' else r >> ws - 1), None
    n = abs(X)
    if op in ('RLn', 'RRn'):
        if n > ws: return 'Error 2'
        r = rot(y, n, op[1] == 'L', 0)
        return r, (None if n == 0 else r & 1 if op == 'RLn' else r >> ws - 1), None
    if op in ('RLCn', 'RRCn'):
        if n > ws + 1: return 'Error 2'
        r = rot(y, n, op[1] == 'L', 1)
        return r & m, r >> ws, None
    if op in ('MASKL', 'MASKR'): return 'Error 2' if n > ws else ((1 << n) - 1 << (ws - n if op == 'MASKL' else 0), None, None)
    if n >= ws: return 'Error 2'
    return (y | 1 << n if op == 'SB' else y & ~(1 << n)), None, None
cases = []; lines = []
MODES = ['42 3', '42 1', '42 2']
for i in range(24000):
    ws = random.choice((random.randint(1, 64), 64, 63, 32, 33, 16, 8)); mode = i % 3; m = (1 << ws) - 1; op = random.choice(list(OPS))
    pick = lambda: random.choice((random.getrandbits(64), random.getrandbits(random.randint(1, 64)), 0, 1, m, m >> 1, (m >> 1) + 1, m - 1)) & m
    x, y, z = pick(), pick(), pick()
    if op[-1] == 'n' or op in ('SB', 'CB', 'MASKL', 'MASKR'): x = random.randint(0, ws + 2) & m
    if op in ('DBL/', 'DBLR') and random.random() < .7: y = random.getrandbits(64) & (1 << random.randint(0, ws)) - 1 & m; x = random.choice((x, y + 1 + random.getrandbits(5) & m))
    c, g = random.getrandbits(1), random.getrandbits(1)
    lines += ['reset', 'press 23 %s 42 44 %s' % (digits(ws % 64), MODES[mode]), 'press %s 36 %s 36 %s' % (digits(z), digits(y), digits(x)), 'press 43 %d 4 43 %d 5 %s' % (5 - c, 5 - g, OPS[op]), 'd', 's']
    cases.append((op, mode, ws, x, y, z, c, g))
out = talk(lines); at = 0
for op, mode, ws, x, y, z, c, g in cases:
    while not out[at].startswith('d|'): at += 1
    shown, lamps = out[at].split('|')[1:3]; st = [l[2:] for l in out[at + 1:at + 5]]; at += 6
    want = expect(op, mode, ws, x, y, z, c); what = (op, 'unsigned 1s 2s'.split()[mode], ws, hex(x), hex(y), hex(z), c, g)
    if isinstance(want, str): check(what, shown.strip(), want); continue
    w = ['%X' % want[0], 'C' in lamps, 'G' in lamps]; gc = c if want[1] is None else bool(want[1]); gg = g if want[2] is None else bool(want[2])
    check(what, ((st[0],) + (('C' in lamps), ('G' in lamps)) + ((st[1],) if len(want) > 3 else ())), ('%X' % want[0], bool(gc), bool(gg)) + (('%X' % want[3],) if len(want) > 3 else ()))
print(f'whole numbers: {good} right {bad} wrong')
open(cmdfile, 'w').write('\n'.join(lines[:6 * 2000]) + '\n')

# --- the example programs
g0, b0 = good, bad
def prog(name, script, want):
    cmds = [f'load {card}/{name}.16c', 'press 23']
    for part in script.split(';'): cmds += ['press ' + ' '.join(str('ABCDEF'.index(w) + 11) if w in 'ABCDEF' else w for w in part.split()), 'run']
    check((name, script), next(l for l in reversed(talk(cmds + ['d'])) if l[0] == 'd').split('|')[1].split()[0].upper(), want)
def crc(bs):
    r = 0xffff
    for b in bs:
        r ^= b << 8
        for _ in range(8): r = r << 1 ^ (0x11021 if r & 0x8000 else 0)
    return '%X' % r
for ws in (8, 13, 16, 32, 64):
    for mode in MODES:
        v = random.getrandbits(ws - 1) | 1 << ws - 1; s = f'{digits(ws % 64)} 42 44 {mode} '
        d = lambda v: ('%X' % v)[-8:]
        prog('BITS', s + f'{digits(v)} 21 A', d(int(bin(v)[2:].zfill(ws)[::-1], 2))); w = v & ~31 or 32; prog('BITS', s + f'{digits(w)} 21 B', d((w & -w).bit_length() - 1)); prog('BITS', s + '0 21 B', d(ws)); prog('BITS', s + '21 C', d(ws))
        prog('BITS', s + f'{digits(v)} 21 D', d(v ^ v >> 1)); prog('BITS', s + f'{digits(v)} 21 D ; 21 E', d(v))
for n in range(1, 8):
    bs = [random.getrandbits(8) for _ in range(n)] if n > 1 else [int(c, 16) + 0x30 for c in '123456789']
    prog('CRC16', '21 A ;' + ';'.join(f' {digits(b)} 21 B ' for b in bs), crc(bs))
import math
for _ in range(10):
    a, b = random.randint(1, 180), random.randint(1, 180)
    prog('GCD', f'{digits(a)} 36 {digits(b)} 21 A', '%X' % math.gcd(a, b)); prog('GCD', f'{digits(a)} 36 {digits(b)} 21 B', '%X' % math.lcm(a, b))
# the seven from Brett's HP-16C video: every number they show, pauses too
import zlib
def dec(v): return ' '.join(str(v))
def video(name, script, want):
    cmds = ['reset', f'load {card}/{name}.16c', 'press 24 3 2 42 44 42 3']
    for part in script.split(';'): cmds += ['press ' + ' '.join(str('ABCDEF'.index(w) + 11) if w in 'ABCDEF' else w for w in part.split()), 'watch']
    check((name, script), [l.split('|')[1].split()[0].upper() for l in talk(cmds) if l[0] == 'd'], [str(w) for w in want])
def lander(burns):
    h, v, f = 500.0, -50, 120; keys = '21 A'; want = ['500.0', '-50.0', '120.0']
    for b in burns:
        keys += f' ; {dec(b)} 31'; b = min(b, f); f -= b; h += v + (b - 5) / 2; v += b - 5
        if h > 0: want += ['%.1f' % h, '%.1f' % v, '%.1f' % f]
        else: return keys, want + ['%.1f' % v, '600D' if v >= -5 else 'DEAD']
quads = lambda a: [a >> s & 255 for s in (24, 16, 8, 0)]
for name in ('MOONLAND', 'DEMO'):
    k, w = lander([0, 0, 0, 0, 0, 5, 30, 30, 30]); assert w[-1] == '600D'; video(name, k, w)
    k, w = lander([0] * 9); assert w[-2:] == ['-90.0', 'DEAD']; video(name, k, w)
    for _ in range(20): k, w = lander([random.randint(0, 40) for _ in range(8)] + [0] * 80); video(name, k, w)
for i in range(60):
    a, n = (0xC0A825C8, 20) if not i else (random.getrandbits(32), random.randint(1, 30)); q = quads(a); m = (1 << 32) - (1 << 32 - n); net = a & m; last = net | m ^ 0xffffffff
    typed = ' 36 '.join(dec(x) for x in q)
    for name in ('SUBNET', 'DEMO'):
        video(name, f'{typed} 21 B ; {dec(n)} 21 C ; 31 ; 31', [str(a)[-8:] if a >= 10 ** 8 else a] + (quads(net) + [str(net)[-8:]]) + quads(last) + [str(last)[-8:]] + [str((1 << 32 - n) - 2)[-8:]])
    video('HEX2DOT', f'23 {digits(a)} 21 9', q + [str(a)[-8:]]); video('DOT2HEX', f'{typed} 21 8', ['%X' % a])
for i in range(12):
    bs = [b'HP', b'123456789'][i] if i < 2 else bytes(random.getrandbits(8) for _ in range(i))
    for name in ('CRC32', 'DEMO'): video(name, '21 E ;' + ';'.join(f' {digits(b)} 21 F ' for b in bs), ['EDB88320'] + ['%X' % zlib.crc32(bs[:k + 1]) for k in range(len(bs))])
video('SPEEDTST', '21 7 ; 45 32', [10000, 0])
print(f'example programs: {good - g0} right {bad - b0} wrong')

# --- the handbook
if len(sys.argv) > 4:
    g0, b0 = good, bad
    text = open(sys.argv[4] + '/SN16CTests/OwnersHandbookTests.swift', encoding='utf-8').read()
    names = {'f': 42, 'g': 43, 'ENTER': 36, '+': 40, '-': 30, '*': 20, '/': 10, 'BSP': 35, 'CHS': 49, 'STO': 44, 'RCL': 45, 'GSB': 21, 'GTO': 22, 'HEX': 23, 'DEC': 24, 'OCT': 25, 'BIN': 26, 'R/S': 31, 'SST': 32, 'Rdn': 33, 'x<>y': 34, '.': 48}
    names.update({c: i + (i > 9) for i, c in enumerate('0123456789ABCDEF')})
    for test in re.findall(r'check\(\[(.*?)\n        \]\)', text, re.S):
        steps = re.findall(r'\("([^"]*)", (?:nil|"([^"]*)")\)', test); cmds = ['reset']
        for keys, shows in steps:
            most = 1000000; w = keys.split()
            if w and w[-1].startswith('steps:'): most = int(w.pop()[6:])
            codes = [str(names[k]) for t in w for k in ([t] if t in names else t)]
            for i, k in enumerate(codes): cmds += ['press ' + k] + (['d'] if i == len(codes) - 1 else []) + [f'run {most if i == len(codes) - 1 else 1000000}']
            if not codes: cmds.append('d')
            cmds.append('d')
        out = [l for l in talk(cmds) if l[0] == 'd']; at = 0
        for keys, shows in steps:
            held, after = out[at], out[at + 1]; at += 2
            if not shows: continue
            m = re.match(r'(held )?(.*?)(?: \[(\w*)\])?$', shows)
            got = held.split('|')[3] if m[1] else after.split('|')[1]
            check((keys, shows), ' '.join(got.split()), m[2])
            if m[3] is not None: check((keys, shows, 'lamps'), after.split('|')[2], m[3])
    print(f'handbook: {good - g0} right {bad - b0} wrong')
sys.exit(bad != 0)
