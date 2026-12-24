#!/usr/bin/env python3
# picture.py DIR WIDTH [colors...] - compares each picture on the screen with BASIC's own points, scaled independently of our code.
import sys, glob
from PIL import Image
CGA = [(0,0,0),(0,0,170),(0,170,0),(0,170,170),(170,0,0),(170,0,170),(170,85,0),(170,170,170),
       (85,85,85),(85,85,255),(85,255,85),(85,255,255),(255,85,85),(255,85,255),(255,255,85),(255,255,255)]
bad = n = 0
for g, spec in zip(sorted(glob.glob(sys.argv[1] + '/g*.pgm')), sys.argv[2:]):
    w, *c = map(int, spec.split(','))
    pts = Image.open(g).crop((0, 0, w, 200))
    rgb = Image.new('RGB', pts.size); rgb.putdata([CGA[c[v]] for v in pts.tobytes()])
    want = rgb.resize((2560, 1600), Image.NEAREST).reduce(5)
    f = Image.open(g.replace('/g', '/f').replace('.pgm', '.ppm'))
    have = f.crop((8, 0, 520, 320)); n += 1
    d = max(max(abs(a - b) for a, b in zip(p, q)) for p, q in zip([want.tobytes()], [have.tobytes()]))
    edge = f.getpixel((3, 5)); e = max(abs(a - b) for a, b in zip(edge, CGA[c[0]]))
    if d > 12 or e > 8: bad += 1; print('picture', g, 'differs by', d, 'edge', e)
print('ok   pictures' if n and not bad else 'FAIL pictures', n)
