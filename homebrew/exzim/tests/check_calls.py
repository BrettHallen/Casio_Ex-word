"""Checks every "jsr @rN" / "jmp @rN" in a linked program: on all paths rN must hold the address of a function.

Why: with -mrelax the linker turns calls into short ones and deletes the instruction that loaded the address. GCC sometimes
marks a load as used by one call when a second call needs it too, and that second call then jumps to a random place. Nothing
warns about it. Usage: check_calls.py exzim.elf (exit status 1 = a bad call). Needs sh-elf-objdump."""
import re, subprocess, sys

elf = sys.argv[1]
out = subprocess.run(['sh-elf-objdump', '-d', elf], capture_output=True, text=True, check=True).stdout
funcs, code, order = {}, {}, []
for l in out.splitlines():
    m = re.match(r'([0-9a-f]{8}) <(_\w[\w.]*)>:', l)
    if m: funcs[int(m[1], 16)] = m[2]
    m = re.match(r'([0-9a-f]{8}):\t[0-9a-f ]+\t(\S+)\s*([^!]*)(?:! ([0-9a-f]+))?', l)
    if m: code[int(m[1], 16)] = (m[2], m[3].strip(), m[4])

def after(st, ins):
    """register state after one ordinary instruction; a state maps rN to a set of values, 'X' = computed"""
    op, args, lit = ins; st = dict(st)
    for r in re.findall(r'@(?:-(r\d+)|(r\d+)\+)', args): st[r[0] or r[1]] = {'X'}
    a = [x for x in re.split(r',(?![^(]*\))', args)] if args else []
    if not a or not re.fullmatch(r'r\d+', a[-1]) or op.startswith(('cmp', 'tst', 'jsr', 'jmp', 'bsrf', 'braf', 'lds', 'ldc')): return st
    d = a[-1]
    if op == 'mov.l' and re.match(r'[0-9a-f]{8} <', a[0]) and lit: st[d] = {int(lit, 16)}
    elif op == 'mov' and re.fullmatch(r'r\d+', a[0]): st[d] = st[a[0]]
    elif op == 'mov.l' and re.match(r'@\(\d+,r15\)|@r15$', a[0]): st[d] = st.get(a[0].replace('@r15', '@(0,r15)'), {'X'})
    else: st[d] = {'X'}
    return st
def store(st, ins):
    m = re.fullmatch(r'(r\d+),(@\(\d+,r15\)|@r15)', ins[1])
    if ins[0] == 'mov.l' and m: st = dict(st); st[m[2].replace('@r15', '@(0,r15)') if m[2] == '@r15' else m[2]] = st[m[1]]
    return st

bad = calls = 0
starts = sorted(funcs)
for f in starts:
    state, work, seen = {f: {f'r{i}': {'arg' if 4 <= i <= 7 else 'junk'} for i in range(16)}}, [f], {}
    while work:
        pc = work.pop(); st = state[pc]; ins = code.get(pc)
        if not ins: continue
        op, args, _ = ins; t = re.match(r'([0-9a-f]{8})\b', args); nxt = []
        slot = op in ('jsr', 'jmp', 'bsr', 'bra', 'rts', 'bt.s', 'bf.s', 'bsrf', 'braf', 'rte')
        if op in ('jsr', 'jmp'): seen[pc] = (op, st[args.strip('@')])
        a = after(store(st, ins), ins)
        if slot: a = after(store(a, code[pc + 2]), code[pc + 2])
        if op in ('jsr', 'bsr', 'bsrf'):
            for i in range(8): a[f'r{i}'] = {'X'}
            nxt = [pc + 4]
        elif op == 'bra': nxt = [int(t[1], 16)]
        elif op in ('rts', 'jmp', 'braf', 'rte'): nxt = []
        elif op in ('bt', 'bf', 'bt.s', 'bf.s'): nxt = [int(t[1], 16), pc + (4 if slot else 2)]
        else: nxt = [pc + 2]
        for n in nxt:
            old = state.get(n)
            new = a if old is None else {r: old.get(r, {'X'}) | a.get(r, {'X'}) for r in old}
            if new != old: state[n] = new; work.append(n)
    for pc, (op, v) in sorted(seen.items()):
        calls += 1
        if any(x in ('junk', 'X') or (x != 'arg' and x not in funcs and not x >> 31) for x in v):
            if funcs[f].startswith(('_sys_', '_ss_line', '_ss_call')) or (op == 'jmp' and v == {'X'} and funcs[f] == '_entry'): continue
            bad += 1; print(f'BAD CALL at {pc:08x} in {funcs[f]}: {op} to', *[x if isinstance(x, str) else hex(x) for x in v])
print(f'{elf}: {calls} indirect calls checked, {bad} bad')
sys.exit(bad != 0)
