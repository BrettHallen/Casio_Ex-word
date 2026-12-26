#!/usr/bin/env python3
"""Checks the engine key by key against exact mathematics (mpmath) and the owner's handbook's rules.  python3 engine.py CALCCLI [file for the commands]"""
import random, subprocess, sys
import mpmath as mp
mp.mp.dps = 60
random.seed(15)
K = dict(ENTER='36', CHS='16', ADD='40', SUB='30', MUL='20', DIV='10', XY='34', RDN='33', RUP='43 33', LSTX='43 36', CLX='43 35', I='42 25', REIM='42 30', DEG='43 7', RAD='43 8',
    GRD='43 9', SQRT='11', EXP='12', TENX='13', POW='14', INV='15', SQ='43 11', LN='43 12', LOG='43 13', SIN='23', COS='24', TAN='25', ASIN='43 23', ACOS='43 24', ATAN='43 25',
    SINH='42 22 23', COSH='42 22 24', TANH='42 22 25', ASINH='43 22 23', ACOSH='43 22 24', ATANH='43 22 25', TOHMS='42 2', TOH='43 2', TORAD='42 3', TODEG='43 3', TOP='43 1', TOR='42 1',
    SIG='49', SIGM='43 49', MEAN='43 0', SDEV='43 48', LR='42 49', EST='42 48', PERM='42 40', COMB='43 40', FACT='42 0', PCT='43 14', DPCT='43 15', INT='43 44', FRAC='42 44', RND='43 34', ABS='43 16',
    BSP='35', PI='43 26', RAN='42 36', RS='31', CLSIG='42 32', PR='43 31', RTN='43 32', SST='21', BST='43 21')
def num(s):
    s = str(s); neg = s.startswith('-'); s = s.lstrip('-'); m, _, e = s.partition('e')
    k = ['48' if c == '.' else c for c in m]
    if neg: k.append('16')
    if e: k += ['26'] + list(e.lstrip('+-')) + (['16'] if e[0] == '-' else [])
    return ' '.join(k)
def keys(text):
    out = []
    for w in text.split():
        if w in K: out.append(K[w])
        elif w.startswith('k'): out.append(w[1:].replace(',', ' '))
        else: out.append(num(w))
    return ' '.join(out)
tests = []                      # (keys, what to look at, expected, slack in units of the 10th digit)
def t(text, *want, slack=0): tests.append((text, want, slack))
D = 'reset'
def dec(v): return mp.mpf(v)

# --- stack, lift, LSTx
t('1 ENTER 2 ENTER 3 ENTER 4', 4, 3, 2, 1)
t('1 ENTER 2 ENTER 3 ENTER 4 ADD 5', 5, 7, 2, 1)
t('1 ENTER 2 ENTER 3 ENTER 4 ADD ADD ADD', 10, 1, 1, 1)
t('1 ENTER 2 ENTER 3 ENTER 4 RDN', 3, 2, 1, 4)
t('1 ENTER 2 ENTER 3 ENTER 4 RUP', 1, 4, 3, 2)
t('1 ENTER 2 CLX 3', 3, 1, 0, 0)
t('1 ENTER 2 BSP 3', 3, 1, 0, 0)
t('1 ENTER 25 BSP 3', 23, 1, 0, 0)
t('7 ENTER 2 SUB LSTX', 2, 5)
t('9 SQRT LSTX', 9, 3)
# --- a second f or g cancels the first; f then g, and g then f, change it
t('9 k42 k42 SQRT', 3)
t('9 k43 k43 SQRT', 3)
t('9 k42 k42 k42 k43 SQRT', 81)
t('3 k43 k42 0', 6)
t('9 k42 k42 k43 SQRT', 81)
t('5 ENTER 3 k44,40,1 LSTX', 0, 3)
t('5 k44,1 3 k45,20,1 k45,1', 5, 15)
t('5 k44,1 3 k44,30,1 k44,20,1 k45,1', 6, 3)
t('5 k44,48,7 1 k42,4,48,7 k45,48,7', 1, 5)
t('12 k44,25 34 k44,24 k45,48,2', 34)
t('3 CHS k44,0 k45,0 CHS', 3, -3)
t('1.5e-7 ENTER CHS', '-1.5e-7'); t('2e99 ENTER 10 MUL', '9.999999999e99'); t('1e-60 SQ', 0)
t('100 ENTER 15 PCT', 15, 100); t('100 ENTER 85 DPCT', -15, 100)
t('0.5 k7,7,7 BSP BSP BSP', '.5')
# --- functions
def one(name, f, lo, hi, n=60, slack=0, pre=''):
    for _ in range(n):
        s = '%.*g' % (random.randint(1, 10), random.uniform(lo, hi))
        t(f'{pre} {s} {name}', f(mp.mpf(s)), slack=slack)
one('SQRT', mp.sqrt, 0, 1000); one('EXP', mp.exp, -200, 200); one('TENX', lambda x: mp.mpf(10) ** x, -90, 90); one('LN', mp.log, 1e-9, 1e5); one('LOG', mp.log10, 1e-9, 1e5)
one('SQ', lambda x: x * x, -1e6, 1e6); one('INV', lambda x: 1 / x, -50, 50)
for u, r in ('DEG', mp.pi / 180), ('RAD', mp.mpf(1)), ('GRD', mp.pi / 200):
    if u != 'RAD': one('SIN', lambda x: mp.sin(x * r), -900, 900, pre=u); one('COS', lambda x: mp.cos(x * r), -900, 900, pre=u); one('TAN', lambda x: mp.tan(x * r) if abs(mp.cos(x * r)) > 1e-40 else mp.mpf('9.999999999e99') * mp.sign(mp.sin(x * r)), -899.9, 899.9, pre=u)
    one('ASIN', lambda x: mp.asin(x) / r, -1, 1, pre=u); one('ACOS', lambda x: mp.acos(x) / r, -1, 1, pre=u); one('ATAN', lambda x: mp.atan(x) / r, -100, 100, pre=u)
for x, s, c in (0, 0, 1), (30, '.5', None), (60, None, '.5'), (90, 1, 0), (180, 0, -1), (270, -1, 0), (360, 0, 1), (6300, 0, -1), (-90, -1, 0):
    if s is not None: t(f'{x} SIN', s)
    if c is not None: t(f'{x} COS', c)
t('90 TAN', '9.999999999e99'); t('45 TAN', 1); t('100 GRD SIN', 1)
one('SINH', mp.sinh, -20, 20); one('COSH', mp.cosh, -20, 20); one('TANH', mp.tanh, -5, 5); one('ASINH', mp.asinh, -1e4, 1e4); one('ACOSH', mp.acosh, 1, 1e4); one('ATANH', mp.atanh, -.94, .94)
one('FACT', lambda x: mp.gamma(x + 1) if x >= 0 or x != int(x) else mp.mpf('-9.999999999e99'), -20, 69, slack=1)
one('TORAD', lambda x: x * mp.pi / 180, -1e3, 1e3); one('TODEG', lambda x: x * 180 / mp.pi, -1e3, 1e3)
for _ in range(60):
    a, b = '%.6g' % random.uniform(0, 60), '%.5g' % random.uniform(-20, 20); t(f'{a} ENTER {b} POW', mp.mpf(a) ** mp.mpf(b))
t('2 CHS ENTER 3 POW', -8); t('2 CHS ENTER 4 POW', 16); t('0 ENTER 5 POW', 0); t('5 ENTER 0 POW', 1); t('8 ENTER 3 INV POW', 2 if 0 else mp.mpf(8) ** mp.mpf('.3333333333'))
# real units (published tables)
for a, b in ('1.999999999', '1.595999999'), ('1.395833333', '1.2345'), ('1.666666666e-2', '.01'), ('1.666666665e-2', '5.99999999e-3'), ('99999999.99', '99999999.59'): t(f'{a} TOHMS', b)
t('1.595999999 TOH', '1.999999997'); t('1.2345 TOH', '1.395833333'); t('1.2345 CHS TOH', '-1.395833333')
t('1.2 INT', 1); t('1.2 CHS INT', -1); t('1.2 CHS FRAC', '-.2'); t('1.23456 RND', '1.2346'); t('k42,8,2 123456 RND', 123000); t('5 CHS ABS', 5)
t('10 ENTER 3 COMB', 120); t('10 ENTER 3 PERM', 720); t('52 ENTER 5 COMB', 2598960)
t('3 ENTER 4 TOP', 5, mp.degrees(mp.atan2(3, 4))); t('30 ENTER 10 TOR', 10 * mp.cos(mp.pi / 6), 5)
t('.5764 k44,36 RAN', '.3422', slack=10 ** 7) ; t('.5764 k44,36 RAN RAN', '.2809', slack=10 ** 7)
t('RAD 3.141592654 SIN', '-4.1e-10', slack=10 ** 9)
# --- complex
def cx(s): return complex(s)
CF = dict(SQRT=mp.sqrt, EXP=mp.exp, LN=mp.log, SIN=mp.sin, COS=mp.cos, TAN=mp.tan, ASIN=mp.asin, ACOS=mp.acos, ATAN=mp.atan, SINH=mp.sinh, COSH=mp.cosh, TANH=mp.tanh, ASINH=mp.asinh, ACOSH=mp.acosh,
    ATANH=mp.atanh, INV=lambda z: 1 / z, SQ=lambda z: z * z, TENX=lambda z: mp.exp(z * mp.log(10)), LOG=lambda z: mp.log(z) / mp.log(10))
for name, f in CF.items():
    for _ in range(25):
        a, b = '%.5g' % random.uniform(-4, 4), '%.5g' % random.uniform(-4, 4)
        w = f(mp.mpc(a, b)); t(f'{a} ENTER {b} I {name}', w.real, slack=30); t(f'{a} ENTER {b} I {name} REIM', w.imag, slack=30)
for op, f in dict(ADD=lambda p, q: p + q, SUB=lambda p, q: p - q, MUL=lambda p, q: p * q, DIV=lambda p, q: p / q, POW=lambda p, q: mp.exp(q * mp.log(p))).items():
    for _ in range(10):
        a, b, c, d = ['%.4g' % random.uniform(-4, 4) for _ in range(4)]; w = f(mp.mpc(a, b), mp.mpc(c, d))
        t(f'{a} ENTER {b} I {c} ENTER {d} I {op}', w.real, slack=30); t(f'{a} ENTER {b} I {c} ENTER {d} I {op} REIM', w.imag, slack=30)
t('3 ENTER 4 I ABS', 5); t('3 ENTER 4 I CHS REIM', 4); t('3 ENTER 4 I CLX 7 REIM', 4); t('3 ENTER 4 I ENTER 7 REIM', 0); t('1 CHS k43,4,8 SQRT REIM', 1)
# --- statistics
P = [(4.63, 0), (5.78, 20), (6.61, 40), (7.21, 60), (7.78, 80)]
S = 'CLSIG ' + ' '.join(f'{y} ENTER {x} SIG' for y, x in P)
t(S, 5); t(S + ' MEAN', 40, '6.402'); t(S + ' SDEV', '31.6227766', '1.237121659', slack=3); t(S + ' LR', '4.856', '.03865'); t(S + ' 70 EST', '7.5615', mp.mpf(1435 * 5 - 200 * mp.mpf('32.01')) / mp.sqrt(mp.mpf(5 * 12000 - 200 ** 2) * (5 * mp.mpf('211.0499') - mp.mpf('32.01') ** 2)))
t(S + ' 1 ENTER 2 SIG 1 ENTER 2 SIGM MEAN', 40, '6.402')
# --- matrices
def mat(name, rows):
    k = {'A': 11, 'B': 12, 'C': 13, 'D': 14, 'E': 15}[name]
    return f'{len(rows)} ENTER {len(rows[0])} k42,23,{k} k42,16,1 ' + ' '.join(f'{v} k44,{k}' for r in rows for v in r)
def get(name, r, c): return f'{r} ENTER {c} k45,43,' + str('ABCDE'.index(name) + 11)
U = 'k42,45 '
for n in 1, 2, 3, 5:
    A = [[random.randint(-9, 9) + (12 if i == j else 0) for j in range(n)] for i in range(n)]; B = [[random.randint(-9, 9)] for _ in range(n)]
    Q = U + mat('A', A) + ' ' + mat('B', B) + ' ' + U; MA = mp.matrix(A); X = mp.lu_solve(MA, mp.matrix(B)); V = MA ** -1
    r, c = random.randint(1, n), random.randint(1, n)
    t(Q + 'k42,26,13 k45,16,12 k45,16,11 DIV ' + get('C', r, 1), X[r - 1], slack=300)
    t(Q + 'k42,26,13 k45,16,11 INV ' + get('C', r, c), V[r - 1, c - 1], slack=300)
    t(Q + 'k42,26,13 k45,16,11 k42,16,9', mp.det(MA), slack=300)
    t(Q + 'k42,26,13 k45,16,11 INV INV ' + get('C', r, c), A[r - 1][c - 1], slack=1000)
    t(Q + 'k42,26,13 k45,16,11 k45,16,12 MUL ' + get('C', r, 1), sum(A[r - 1][j] * B[j][0] for j in range(n)))
    t(Q + 'k45,16,11 k42,16,4 ' + get('A', r, c), A[c - 1][r - 1])
    t(Q + 'k45,16,11 k42,16,7', max(sum(map(abs, x)) for x in A)); t(Q + 'k45,16,11 k42,16,8', mp.sqrt(sum(v * v for x in A for v in x)))
    t(Q + 'k42,26,13 k45,16,11 3 MUL ' + get('C', r, c), 3 * A[r - 1][c - 1])
    t(Q + 'k45,23,11', n, n)
t(U + mat('A', [[1, 2], [2, 4]]) + ' k45,16,11 k42,16,9', 0)
# --- errors (as "E n")
for k, e in ('0 INV', 0), ('1 CHS SQRT', 0), ('0 LN', 0), ('2 ASIN', 0), ('1 ENTER 0 DIV', 0), ('k45,16,11 SIN', 1), ('CLSIG MEAN', 2), ('100 k44,25 k45,24', 3), ('k22,5', 4), \
        ('k43,4,25 12 k44,25 k43,4,25', 6), ('300 k42,23,24', 10), ('k45,16,11 k45,16,12 MUL', 11), ('1 k45,11', 3): t(k, f'E{e}')

p = subprocess.Popen([sys.argv[1]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, encoding='latin-1')
text = ''.join(f'reset\npress {keys(k)}\ns\nd\n' for k, _, _ in tests)
if len(sys.argv) > 2: open(sys.argv[2], 'w').write(text)          # for sh4.sh
out = p.communicate(text, timeout=100)[0].split('\n')
out = [l for l in out if l]
i = bad = 0
def ulp(v): return mp.mpf(10) ** (mp.floor(mp.log10(abs(v))) - 9) if v else mp.mpf(10) ** -10
for k, want, slack in tests:
    extra = []
    while i < len(out) and out[i].startswith('press'): extra.append(out[i]); i += 1
    st = [l.split('|') for l in out[i:i + 6]]; disp = out[i + 6][2:]; i += 7
    ok = not extra
    if isinstance(want[0], str) and want[0].startswith('E'): ok &= disp == 'Error ' + want[0][1:]
    else:
        ok &= not disp.startswith('Error')
        for got, w in zip(st, want):
            w = mp.mpf(w); g = mp.mpf(got[2])
            if abs(w) < mp.mpf(10) ** -100 or (isinstance(want[0], mp.mpf) and k[-3:] in ('SIN', 'COS', 'TAN') and abs(w) < mp.mpf(10) ** -40): w = mp.mpf(0)
            ok &= g == w if w == 0 and not slack else abs(g - w) <= ulp(w) * (mp.mpf('.500001') + slack)
    if not ok:
        bad += 1
        if bad < 40: print('BAD', k, '->', [s[2] for s in st], repr(disp), 'expected', [mp.nstr(mp.mpf(w), 14) if not str(w).startswith('E') else w for w in want], extra)
print(len(tests) - bad, 'right,', bad, 'wrong')
sys.exit(bad > 0)
