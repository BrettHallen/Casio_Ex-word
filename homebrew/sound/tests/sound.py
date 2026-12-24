#!/usr/bin/env python3
"""sound.py FILE [-v] [HERTZ:MS...] - checks the tones in what reached the speaker (-v lists them). Without a list: what SNDTEST plays."""
import array, sys
a = array.array('h', open(sys.argv[1], 'rb').read())
if sys.byteorder == 'little': a.byteswap()
def tones(a):
    i, n, out = 0, len(a), []
    while i < n:
        while i < n and a[i] == 0: i += 1
        j, z = i, 0
        while j < n and z < 40: z = z + 1 if a[j] == 0 else 0; j += 1
        s = a[i:j - z]
        up = [k for k in range(1, len(s)) if s[k - 1] < 0 <= s[k]]
        if len(up) > 2: out.append((i / 16000, len(s) / 16, (len(up) - 1) * 16000 / (up[-1] - up[0]), max(s)))
        i = j
    return out
if __name__ == '__main__':
    t = tones(a)
    for x in t if '-v' in sys.argv else []: print('%.2f s  %.0f ms  %.1f Hz  peak %d' % x)
    want = [(f, 300, v) for v in (1500, 5000, 16000) for f in (440, 880, 1760)]
    e = 5000 / 16
    want += [(f, n * e - 37.5, 5000) for f, n in ((523, 1), (523, 1), (784, 1), (784, 1), (880, 1), (880, 1), (784, 2),
             (698, 1), (698, 1), (659, 1), (659, 1), (587, 1), (587, 1), (523, 2))]
    given = [x.split(':') for x in sys.argv[2:] if x != '-v']
    if given: want = [(int(f), int(ms), 1500) for f, ms in given]
    ok = len(t) == len(want) and all(abs(f / g - 1) < .003 and abs(ms - m) < 10 and p == v for (_, ms, f, p), (g, m, v) in zip(t, want))
    print('ok   tones' if ok else 'FAIL tones: %d of %d' % (len(t), len(want)))
