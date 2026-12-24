#!/usr/bin/env python3
# view.py DIR OUT.png [first] [count] - the emulator's frames on one sheet, 3 a row
import sys, glob
from PIL import Image
f = sorted(glob.glob(sys.argv[1] + '/f*.ppm')); a = int((sys.argv + [0])[3]) if len(sys.argv) > 3 else 0
f = f[a:a + (int(sys.argv[4]) if len(sys.argv) > 4 else 6)]
o = Image.new('RGB', (2 * 532, ((len(f) + 1) // 2) * 420), 'gray')
for i, p in enumerate(f):
    o.paste(Image.open(p), (i % 2 * 532, i // 2 * 420)); o.paste(Image.open(p.replace('/f', '/p')), (i % 2 * 532, i // 2 * 420 + 322))
o.save(sys.argv[2])
