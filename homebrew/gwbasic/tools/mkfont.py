#!/usr/bin/env python3
"""mkfont.py 6x12.pcf.gz FONT8X8_DIR > font.h - makes the two code page 437 fonts of the EX-word port.

6 x 12, for text: X11's misc-fixed "6x12" (package xfonts-base; "Public domain font. Share and enjoy.").
8 x 8, for text in the graphics modes: github.com/dhepper/font8x8 (public domain). What it lacks is cut down from the 6 x 12 font."""
import glob, gzip, io, re, sys
from PIL import Image, ImageDraw, ImageFont
CP = ' ☺☻♥♦♣♠•◘○◙♂♀♪♫☼►◄↕‼¶§▬↨↑↓→←∟↔▲▼' + bytes(range(32, 127)).decode() + '⌂' + bytes(range(128, 255)).decode('cp437') + ' '
f = ImageFont.truetype(io.BytesIO(gzip.open(sys.argv[1]).read()), 12)
big = []
for c in CP:
    im = Image.new('1', (6, 12)); d = ImageDraw.Draw(im); d.fontmode = '1'; d.text((0, 0), c, font=f, fill=1)
    big.append([sum((im.getpixel((x, y)) > 0) << (7 - x) for x in range(6)) for y in range(12)])
have = {}
for p in glob.glob(sys.argv[2] + '/*.h'):
    for row, code in re.findall(r'\{([^{}]*)\}\s*,?\s*//\s*U\+([0-9A-Fa-f]{4})', open(p, encoding='utf-8', errors='replace').read()):
        have[int(code, 16)] = [int(f'{int(v, 16):08b}'[::-1], 2) for v in row.split(',') if v.strip()]
small = []
for i, c in enumerate(CP):
    g = have.get(ord(c))
    if not g or len(g) != 8 or (c != ' ' and not any(g)): g = big[i][2:10] if any(big[i]) else [0] * 8
    small.append(g)
print('/* Made by tools/mkfont.py: 6 x 12 from X11 misc-fixed, 8 x 8 from github.com/dhepper/font8x8. Both are public domain. Bit 7 = left */')
for name, font, n in (('font6x12', big, 12), ('font8x8', small, 8)):
    print(f'static const unsigned char {name}[256][{n}] = {{')
    for i, g in enumerate(font): print('\t{ ' + ', '.join(f'0x{v:02x}' for v in g) + f' }},  /* {i:02x} */')
    print('};')
