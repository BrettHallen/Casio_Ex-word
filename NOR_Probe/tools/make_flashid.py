#!/usr/bin/env python3
"""
Create the FLASHID.BIN placeholder for the Flash ID probe (UPDADN2/3.BIN).

It is 16 tagged 512-byte sectors (8 KB). The probe writes its log into them;
read it back with tools/read_flashid.py. Same tag format as NOR SD Dump's
NORDUMP.BIN (tag, 8-byte random nonce, sector index, sector count).

Usage:
    python3 make_flashid.py "/Volumes/NO NAME/FLASHID.BIN"
"""
import os, secrets, struct, sys

TAG = b"EXWNORDUMP-SLOT1"
SECTORS = 16


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    path = sys.argv[1]
    if os.path.basename(path).upper() != "FLASHID.BIN":
        sys.exit("The file must be called FLASHID.BIN (the probe opens that name).")
    nonce = secrets.token_bytes(8)
    filler = (bytes(range(32, 256)) + bytes(range(0, 256)))[:480]
    with open(path, "wb") as f:
        for i in range(SECTORS):
            f.write(TAG + nonce + struct.pack(">II", i, SECTORS) + filler)
        f.flush()
        os.fsync(f.fileno())
    print(f"Wrote {path}: {SECTORS} sectors, nonce {nonce.hex()}")
    print("Eject the card properly before putting it in the Ex-word.")


if __name__ == "__main__":
    main()
