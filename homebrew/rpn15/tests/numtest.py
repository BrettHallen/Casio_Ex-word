#!/usr/bin/env python3
"""num.c against mpmath with 60 digits: is every answer the exact one, rounded to 10 digits?  python3 numtest.py NUMCLI [seed]"""
import collections, random, subprocess, sys
import mpmath as m
from mpmath import mpf
m.mp.dps = 60
random.seed(int(sys.argv[2]) if len(sys.argv) > 2 else 5)
PI13 = mpf('3.141592653590')            # radians are reduced with 13 digits of pi, as on the 15C
cases = []
def r(lo, hi, sign=True):
    e = random.randint(lo, hi); d = random.choice([10, 10, 10, 3, 1]); k = random.randint(10 ** (d - 1), 10 ** d - 1)
    return ('-' if sign and random.random() < .5 else '') + f'{k}e{e - d + 1}'
def one(name, a, *f): cases.append((name, a, '0', [g(mpf(a)) for g in f]))
for i in range(3000):
    a, b = r(-5, 5), r(-5, 5); x, y = mpf(a), mpf(b)
    cases += [('add', a, b, [x + y]), ('sub', a, b, [x - y]), ('mul', a, b, [x * y]), ('div', a, b, [x / y])]
    a, b = r(-2, 2, False), r(-2, 1); cases.append(('pow', a, b, [mpf(a) ** mpf(b)]))
    a = r(-90, 90, False); one('sqrt', a, m.sqrt); one('ln', a, m.ln)
    one('ln', r(-1, 0, False), m.ln)
    a = r(-9, 1); one('exp', a, m.exp); one('p10', a, lambda x: mpf(10) ** x)
    one('atan', r(-9, 9), m.atan)
    a = r(-6, -1); one('asin', a, m.asin); one('acos', a, m.acos); one('atanh', a, m.atanh)
    a = r(-6, 1); one('sinh', a, m.sinh); one('cosh', a, m.cosh); one('tanh', a, m.tanh); one('asinh', a, m.asinh)
    one('acosh', r(0, 3, False), m.acosh)
    for name, half in ('sd', mpf(180)), ('sr', PI13), ('sg', mpf(200)):
        # whole quarter turns are taken off first, with that pi, and the rest is exact
        def turn(x, f): k = m.nint(2 * x / half); y = (x - k * half / 2) * (1 if half == PI13 else m.pi / half); return f(int(k) % 4, y)
        one(name, r(-4, 1 if name == 'sr' else 3), lambda x: turn(x, lambda k, y: [m.sin(y), m.cos(y), -m.sin(y), -m.cos(y)][k]), lambda x: turn(x, lambda k, y: [m.cos(y), -m.sin(y), -m.cos(y), m.sin(y)][k]))
    a = r(-3, 1)
    if mpf(a) != int(mpf(a)) and -60 < mpf(a) < 69: one('fact', a, lambda x: m.gamma(x + 1))
p = subprocess.run([sys.argv[1]], input=''.join(f'{f} {a} {b}\n' for f, a, b, _ in cases), capture_output=True, text=True, timeout=60)
out = p.stdout.splitlines(); right = 0; wrong = collections.Counter()
if p.returncode or len(out) != len(cases): sys.exit(f'crashed: {p.returncode}, {len(out)} answers. {p.stderr[:500]}')
for (f, a, b, want), line in zip(cases, out):
    for got, w in zip(line.split(), want):
        if abs(w) < mpf('1e-45') and f[0] == 's': ok = mpf(got) == 0              # sine of a multiple of 180 degrees
        elif not mpf('1e-99') < abs(w) < mpf('9.999999999e99'): continue
        else: ok = abs(mpf(got) - w) <= mpf('.5000001') * mpf(10) ** (m.floor(m.log10(abs(w))) - 9)
        if ok: right += 1
        else:
            wrong[f] += 1
            if sum(wrong.values()) < 10: print('BAD', f, a, b, line, m.nstr(w, 15))
print(right, 'right,', sum(wrong.values()), 'wrong')
sys.exit(bool(wrong))
