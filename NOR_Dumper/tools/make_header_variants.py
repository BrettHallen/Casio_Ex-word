#!/usr/bin/env python3
"""
Write header-variant copies of an UPDADN payload, for a unit whose Test Menu
OS-UPDATE loader rejects the known "CASIO CY10x ADDIN MODULE FOR RELEASE ROM".

The loader scans \\crdN\\UPDADNZ.BIN, Y, ... A, 9 ... 1 and runs the first file
whose 128-byte header starts with its own magic string (compared up to and
including the NUL). It then uses the load/entry words at +0x30/+0x34, so only
the text changes between variants. NOR SD Dump v3.1 prints the header it was
started with, so the screen tells you which spelling the unit accepts.

Usage:
    python3 make_header_variants.py sdcard/UPDADN2.BIN OUTDIR
Copy every OUTDIR/UPDADN?.BIN to the card root (remove any other UPDADN*.BIN).
"""
import os, sys

TAIL = "ADDIN MODULE FOR RELEASE ROM"
# (5-char family, separator). Known: CY10x (DP5/DP6/XD-D), CY10x2 (CY167), CY70x (DP9 CY700),
# DY3xx (ARM units, not SH). The rest are guesses for the DP7 XD-N generation (CY46x).
VARIANTS = [
    ("CY10x", " "), ("CY10x", "2"), ("CY10x", "3"), ("CY10x", "4"),
    ("CY40x", " "), ("CY40x", "2"), ("CY46x", " "), ("CY46x", "2"),
    ("CY4xx", " "), ("CY41x", " "), ("CY42x", " "), ("CY43x", " "),
    ("CY44x", " "), ("CY45x", " "), ("CY47x", " "), ("CY48x", " "),
    ("CY16x", " "), ("CY16x", "2"), ("CY20x", " "), ("CY30x", " "),
    ("CY50x", " "), ("CY60x", " "), ("CY70x", " "), ("CY468", " "),
    ("CY10X", " "), ("CY46X", " "), ("CY40X", " "), ("CYxxx", " "),
]
LETTERS = "ZYXWVUTSRQPONMLKJIHGFEDCBA987654321"


def main():
    src, out = sys.argv[1], sys.argv[2]
    data = bytearray(open(src, "rb").read())
    if not data.startswith(b"CASIO CY10x"):
        sys.exit("source doesn't start with a CASIO CY10x header")
    os.makedirs(out, exist_ok=True)
    assert len(VARIANTS) <= len(LETTERS)
    for (fam, sep), letter in zip(VARIANTS, LETTERS):
        magic = f"CASIO {fam}{sep}{TAIL}".encode()
        assert len(magic) == 40, magic
        v = bytearray(data)
        v[0:41] = magic + b"\0"
        name = os.path.join(out, f"UPDADN{letter}.BIN")
        open(name, "wb").write(v)
        print(f"{os.path.basename(name)}  {magic.decode()}")


if __name__ == "__main__":
    main()
