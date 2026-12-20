#!/usr/bin/env python3
"""
Make a PATCH.BIN that puts an ORIGINAL built-in plugin back, from your
verified XD-A4800 NOR dump. Run the NOR Patch WRITE build for the same
target with it to undo a patch.

Usage:
    python3 make_restore.py C104_NOR.BIN "/Volumes/NO NAME/PATCH.BIN" [--target dap412]
Targets: dap412 (default), cap026, cap034, cap035, cj136m
"""
import argparse, hashlib, sys

TARGETS = {
    "dap412": (0xE02000, 0x179C8),
    "cap026": (0x61A000, 0x4BFC),
    "cap034": (0x62E000, 0x5E3C),
    "cap035": (0x634000, 0x4CDE),
    "cj136m": (0x4A8000, 0x5A4C),
}
DUMP_SHA256 = "cb4be1829f6c770cd2206a0adda033edd29718657c37e4def643f68e571b67c2"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("nor")
    ap.add_argument("out")
    ap.add_argument("--target", default="dap412", choices=sorted(TARGETS))
    a = ap.parse_args()
    nor = open(a.nor, "rb").read()
    if hashlib.sha256(nor).hexdigest() != DUMP_SHA256:
        sys.exit("That is not the verified XD-A4800 dump (sha256 mismatch).")
    addr, size = TARGETS[a.target]
    slot = nor[addr:addr + size]
    assert slot[:16] == b"CASIODICPLUGIN10" and slot[16:22] == a.target.encode()
    with open(a.out, "wb") as f:
        f.write(slot)
    print(f"Wrote {a.out}: original {a.target}, {len(slot)} bytes")


if __name__ == "__main__":
    main()
