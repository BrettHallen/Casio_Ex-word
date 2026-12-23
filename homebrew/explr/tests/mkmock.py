# Builds a small fake EX-word file tree for the PC preview: tests/mockfs/{drv0,data0,crd0}
import os, sys
root = sys.argv[1]
def w(p, b):
    p = os.path.join(root, p); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(b)
w('drv0/user.inf', b'brett\x00')
w('drv0/sys_bak/sysram.dat', b'\x00' * 10 + b'_FLASH_IS_ALIVE_' + b'\x00' * 8 + b'Clueless Engineer'.ljust(26) + bytes(range(256)) * 7)
w('drv0/CASIOTXT/README.TXT', b'EX-word text file\r\nLine two\r\n\r\n' + ('A long line of text that should wrap at sixty-four columns on screen ' * 3).encode() + b'\r\n' + '日本語'.encode('shift_jis') + b'\r\n' + b''.join(b'line %d\r\n' % i for i in range(60)))
for i in range(40): os.makedirs(os.path.join(root, 'data0/cj%03d' % (100 + i)), exist_ok=True)
W, H = 120, 40          # .gra: a framed checker + diagonal
rows = bytearray()
for y in range(H):
    bits = [1 if (x in (0, W - 1) or y in (0, H - 1) or x == y * 3 or ((x // 8 + y // 8) % 2 and 20 < x < 100)) else 0 for x in range(W)]
    for i in range(0, W, 8): rows.append(sum(b << (7 - j) for j, b in enumerate(bits[i:i + 8])))
w('data0/cj136/title.gra', bytes([W >> 8, W & 255, H >> 8, H & 255]) + bytes(rows))
w('data0/cj136/guide01.htm', '●類語例解辞典＜小学館＞'.encode('shift_jis'))
w('crd0/SDBOOT.BIN', b'EXWSDBOOT1' + bytes(6) + bytes(2000))
os.makedirs(os.path.join(root, 'crd0/HOMEBREW'), exist_ok=True)
for d in (b'\x82\xa0ECHO~1', b'\x83J\x83E~1', b'ZEBRA'): os.makedirs(os.path.join(root.encode(), b'crd0', d), exist_ok=True)

# fake NOR with a C104-style \\sys0 directory table at 0x460BB0 (see load_sys0 in explr.c)
import struct
nor = bytearray(b'\xff' * 0x500000)
ents = [(b'programs', 0, 0xffff, 0, 0, 0x80000316), (b'sys_bin', 3, 0xffff, 14, 0, 0x80000316), (b'bmp', 4, 0xffff, 0, 0, 0x80000316)]
plug = b'CASIODICPLUGIN10cj136m' + bytes(range(256)) * 2
nor[0x4a8000:0x4a8000 + len(plug)] = plug
gra = open(os.path.join(root, 'data0/cj136/title.gra'), 'rb').read()
nor[0x470000:0x470000 + len(gra)] = gra
ents += [(b'cj136m.dca', 0xffff, 3, 0x4a8000, len(plug), 0x50d), (b'modelcfg.bin', 0xffff, 3, 0x463000, 0x40, 0x10c),
         (b'logo.gra', 0xffff, 4, 0x470000, len(gra), 0x10c)]
p = 0x460bb0
for n, a, b, o, sz, at in ents:
    nor[p:p + 32] = n.ljust(16, b'\0') + struct.pack('>HHIII', a, b, o, sz, at); p += 32
w('nor.bin', bytes(nor))
