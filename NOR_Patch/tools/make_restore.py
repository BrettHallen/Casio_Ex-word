#!/usr/bin/env python3
"""
Make a PATCH.BIN that puts an ORIGINAL built-in plugin back, from your
verified NOR dump. Run the NOR Patch WRITE build for the same target with it
to undo a patch.

Usage (XD-A4800, built-in target table):
    python3 make_restore.py C104_NOR.BIN "/Volumes/NO NAME/PATCH.BIN" [--target dap412]
Targets: dap412 (default), cap026, cap034, cap035, cj136m

Usage (any other unit, e.g. XD-N4800): the slot is looked up in the dump's own
sys0 directory, and the dump must match the SHA-256 you recorded for it:
    python3 make_restore.py C468_NOR.BIN PATCH.BIN --target cz136m \
        --sha <sha256 from XD-N4800/NOR/SHA256SUMS.txt>
"""
import argparse, hashlib, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from find_slots import sys0_dir  # noqa: E402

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
    ap.add_argument("--target", default="dap412")
    ap.add_argument("--sha", help="expected SHA-256 of a non-C104 dump (from its SHA256SUMS.txt)")
    a = ap.parse_args()
    nor = open(a.nor, "rb").read()
    sha = hashlib.sha256(nor).hexdigest()
    if sha == DUMP_SHA256:
        if a.target not in TARGETS:
            sys.exit(f"Unknown XD-A4800 target {a.target}; choose from {', '.join(sorted(TARGETS))}.")
        addr, size = TARGETS[a.target]
    else:
        if not a.sha:
            sys.exit(f"Not the verified XD-A4800 dump (sha256 {sha}).\n"
                     "For another unit pass --sha with the value recorded when it was dumped.")
        if sha != a.sha.lower():
            sys.exit(f"sha256 mismatch: dump is {sha}, expected {a.sha}.")
        files = sys0_dir(nor)
        if a.target + ".dca" not in files:
            sys.exit(f"{a.target}.dca is not in this dump's sys0 directory.")
        addr, size = files[a.target + ".dca"]
    slot = nor[addr:addr + size]
    assert slot[:16] == b"CASIODICPLUGIN10" and slot[16:16 + len(a.target)] == a.target.encode()
    with open(a.out, "wb") as f:
        f.write(slot)
    print(f"Wrote {a.out}: original {a.target} from {addr:#x}, {len(slot)} bytes")


if __name__ == "__main__":
    main()
