#!/usr/bin/env python3
"""
Print the log the Flash ID probe wrote into FLASHID.BIN, and save it as
FLASHID.TXT next to the file (or in --out-dir).

Usage:
    python3 read_flashid.py "/Volumes/NO NAME/FLASHID.BIN" [--out-dir DIR]
"""
import argparse, os, sys

TAG = b"EXWNORDUMP-SLOT1"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("path")
    ap.add_argument("--out-dir")
    a = ap.parse_args()
    data = open(a.path, "rb").read()
    if data[:16] == TAG:
        sys.exit("Nothing was written: FLASHID.BIN is still a placeholder.")
    text = data.split(b"\0", 1)[0].decode("ascii", "replace")
    print(text)
    out = os.path.join(a.out_dir or os.path.dirname(os.path.abspath(a.path)), "FLASHID.TXT")
    with open(out, "w", newline="") as f:
        f.write(text)
    print(f"[saved {out}]")


if __name__ == "__main__":
    main()
