#!/usr/bin/env python3
"""Split \\crd0\\LABELS.BIN (written by MAPPER4) into files: out/<folder>/<name>.
Usage: python3 labels_split.py LABELS.BIN [outdir]"""
import os, struct, sys

def main():
    src = sys.argv[1]; outdir = sys.argv[2] if len(sys.argv) > 2 else "labels_out"
    d = open(src, "rb").read(); o = 0; n = 0
    while o + 72 <= len(d):
        if d[o:o+4] != b"LBL4":
            sys.exit(f"bad record magic at 0x{o:x}")
        path = d[o+4:o+64].split(b"\0")[0].decode("ascii", "replace")
        size, stored = struct.unpack(">II", d[o+64:o+72]); o += 72
        if path == "END": break
        data = d[o:o+stored]; o += stored + ((4 - stored % 4) % 4)
        parts = path.replace("\\\\", "").split("\\")          # data0, cjNNN, file
        dst = os.path.join(outdir, *parts[1:])
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        open(dst, "wb").write(data); n += 1
        if stored < size: print(f"{path}: truncated {stored}/{size}")
    print(f"{n} files -> {outdir}")

if __name__ == "__main__":
    main()
