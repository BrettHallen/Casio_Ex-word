#!/usr/bin/env python3
"""
Create the PATCHLOG.BIN placeholder for NOR Patch (UPDADN2/3.BIN).

272 tagged 512-byte sectors: the first 256 receive a backup of the 128 KB
flash sector before it is changed, the last 16 the text log. Read it back
with tools/read_patchlog.py.

Usage:
    python3 make_patchlog.py "/Volumes/NO NAME/PATCHLOG.BIN"
"""
import os, secrets, struct, sys

TAG = b"EXWNORDUMP-SLOT1"
SECTORS = 256 + 16


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    path = sys.argv[1]
    if os.path.basename(path).upper() != "PATCHLOG.BIN":
        sys.exit("The file must be called PATCHLOG.BIN.")
    nonce = secrets.token_bytes(8)
    filler = (bytes(range(32, 256)) + bytes(range(0, 256)))[:480]
    with open(path, "wb") as f:
        for i in range(SECTORS):
            f.write(TAG + nonce + struct.pack(">II", i, SECTORS) + filler)
        f.flush()
        os.fsync(f.fileno())
    print(f"Wrote {path}: {SECTORS} sectors, nonce {nonce.hex()}")


if __name__ == "__main__":
    main()
