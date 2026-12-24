#!/usr/bin/env python3
"""Runs published HP-15C programs and compares the answers with those JRPN's own tests expect.

    python3 -I published.py CALCCLI JRPN_FOLDER [name part]

JRPN (github.com/zathras/jrpn, GPL-3) is not part of this repository: clone it, and this script reads the programs and the
expected answers from there."""
import re, subprocess, sys
cli, jrpn, only = sys.argv[1], sys.argv[2], (sys.argv[3] if len(sys.argv) > 3 else '')
src = open(jrpn + '/test/program_test_15c.dart', encoding='utf-8').read()
src = src[src.index('const _programs'):src.index('class _Program ')]
src = re.sub(r'^\s*//.*$', '', src, flags=re.M)
STR = r"'((?:[^'\\]|\\.)*)'"
KEYS = {'ENTER': '36', 'EEX': '26', 'CHS': '16', 'STO': '44', 'RCL': '45', '+': '40', '×': '20', '*': '20', '÷': '10', '/': '10', '-': '30', '–': '30',
    'x↔y': '34', 'X<=>Y': '34', 'DEG': '43 7', '->DEG': '43 3', 'RAD': '43 8', '->RAD': '42 3', 'FIX': '42 7', '→H': '43 2', 'DIM': '42 23', '(i)': '24', 'I': '25',
    'CF': '43 5', 'SF': '43 4', 'R/S': '31', 'CLx': '43 35', 'SOLVE': '42 10', 'INTEGRATE': '42 20', 'RE<=>IM': '42 30', 'Re<=>Im': '42 30', 'PI': '43 26',
    'MATRIX': '42 16', 'USER': '42 45', 'argA': '11', 'argB': '12', 'argC': '13', 'argD': '14', 'argE': '15', 'x!': '42 0', 'LN': '43 12', '1/x': '15', 'COS': '24',
    'SIN': '23', 'TAN': '25', 'rDown': '33', 'rUp': '43 33', 'GSB': '32'}
def digits(s): return ' '.join('48' if c == '.' else str('ABCDE'.index(c) + 11) if c in 'ABCDE' else c for c in s)
good = bad = 0
for block in re.split(r'_Program\(', src)[1:]:
    head, _, pauses = block.partition('pauseValues:')
    strings = [re.sub(r"\\(.)", r'\1', s) for s in re.findall(STR, head)]
    path, script = strings[0], ''.join(strings[1:])
    if only not in path: continue
    want = [a or b for a, b in re.findall(r"'([^']*)'|(-?[\d.]+(?:e-?\d+)?)", pauses.split(']')[0])]
    p = subprocess.Popen([cli], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    def ask(line):
        p.stdin.write((line + '\n').encode()); p.stdin.flush(); return p.stdout.readline().decode('latin-1').rstrip('\n').split('|')
    def say(line): p.stdin.write((line + '\n').encode()); p.stdin.flush()
    trouble = []; paused = []
    r = ask(f'load {jrpn}/test/HP-15C_4.4.00_Programs/{path}')
    if r[1] != '0': trouble.append('load ' + repr(r))
    user = False
    def run():
        say('run')
        while True:
            r = p.stdout.readline().decode('latin-1').rstrip('\n').split('|')
            if r[0] == 'pause': paused.append(r[1])
            elif r[0] == 'stop':
                if r[2] != '-1' or r[3] != '0': trouble.append('error %s run %s' % (r[2], r[3]))
                return
            else: trouble.append(repr(r)); return
    words = script.split(); i = 0; checks = 0
    while i < len(words) and not trouble:
        w = words[i]; i += 1
        if re.fullmatch(r'\d*\.?\d*', w): say('press ' + digits(w))
        elif w in 'ABCDE': say('press ' + ('' if user else '42 ') + digits(w)); run()
        elif w in ('->', '→'):
            v = words[i]; i += 1; checks += 1
            x = ask('x'); f = ask('fmt ' + v)
            if x[1] != f[1]: trouble.append(f'check {checks}: {x[1]} ({x[2]}), expected {f[1]}')
        elif w in ('f', 'g'): pass
        elif w in ('SOLVE', 'INTEGRATE', 'GSB'):
            v = words[i]; i += 1; say(f'press {KEYS[w]} {digits(v)}'); run()
        elif w == 'STO' or w == 'RCL':
            v = words[i]; i += 1; say('press ' + KEYS[w] + ' ' + (KEYS[v] if v in KEYS else digits(v)))
        else:
            say('press ' + ('42 25' if w == 'I' else KEYS[w]))
            if w == 'USER': user = not user
            if w == 'R/S': run()
    if not trouble:
        shown = [ask('fmt ' + w)[1] if re.fullmatch(r'-?[\d.]+(e-?\d+)?', w) else w for w in want]
        # the display format may have changed since, so compare loosely
        if len(shown) != len(paused): trouble.append(f'pauses {paused}, expected {want}')
        else:
            for a, b, w in zip(paused, shown, want):
                if a.replace(' ', '').lower() != b.replace(' ', '') and (w == b or abs(float(a.replace(',', '').replace(' ', 'e')) - float(w)) > 1e-3 * abs(float(w))): trouble.append(f'pause {a}, expected {w}')
    p.stdin.close(); p.wait()
    if trouble: bad += 1; print('BAD ', path, '\n     ', trouble[0])
    else: good += 1
print(good, 'programs right,', bad, 'wrong')
