#!/usr/bin/env python3
"""mkbig.py IN.raw OUT.BIG - fills in the file size and CRC-32 in the header of a big program (see big.h)."""
import struct, sys, zlib
d = bytearray(open(sys.argv[1], 'rb').read())
if d[:16] != b'EXWBIGAPP1' + bytes(6): sys.exit('no EXWBIGAPP1 header')
d += bytes(-len(d) % 32)
struct.pack_into('>I', d, 20, len(d))
struct.pack_into('>I', d, 36, zlib.crc32(d[64:]))
open(sys.argv[2], 'wb').write(d)
base, size, end, stack = struct.unpack_from('>4I', d, 16)
print(f'{sys.argv[2]}: {len(d):,} bytes in the file, {end - base:,} in memory, {stack:,} stack')
