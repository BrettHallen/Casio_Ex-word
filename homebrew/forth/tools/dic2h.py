#!/usr/bin/env python3
"""dic2h.py IN.dic OUT.h - a dictionary saved by pForth (pf_save.c describes the file) as the pfdicdat.h that is compiled in."""
import struct, sys
d = open(sys.argv[1], 'rb').read()
if d[:4] != b'FORM' or d[8:12] != b'P4TH': sys.exit('not a pForth dictionary')
at, parts = 12, {}
while at < len(d):
    name, size = struct.unpack_from('>4sI', d, at)
    parts[name] = d[at + 8:at + 8 + size]
    at += 8 + size
version, context, header, code, entry, names, codes, prims, ustack, rstack, flags, fsize, cell, *_ = struct.unpack_from('>13I', parts[b'P4DI'])
if cell != 4 or not flags & 1 or fsize: sys.exit(f'wrong kind of dictionary: cell {cell}, flags {flags}, float {fsize}')
def table(name, b):
    b += bytes(-len(b) % 4 + 4)
    return f'static const uint8_t {name}[] __attribute__((aligned(4))) = {{\n' + '\n'.join(','.join(map(str, b[i:i + 32])) + ',' for i in range(0, len(b), 32)) + '\n};\n'
with open(sys.argv[2], 'w') as f:
    f.write(f'/* made by tools/mkdic.sh */\n#define HEADERPTR ({header})\n#define RELCONTEXT ({context})\n#define CODEPTR ({code})\n#define IF_LITTLE_ENDIAN (0)\n')
    f.write(table('MinDicNames', parts[b'P4NM']) + table('MinDicCode', parts[b'P4CD']))
print(f'dictionary: {header:,} bytes of names, {code:,} of code')
