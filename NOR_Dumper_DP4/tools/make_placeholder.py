#!/usr/bin/env python3
"""
Create the NORDUMP.BIN placeholder for the DATAPLUS 4 UPDADN2.BIN NOR dumper.

Every 512-byte sector starts with a tag the payload looks for before it
overwrites that sector:

    0..15   b"EXWNORDUMP-SLOT1"
    16..23  8-byte random nonce (same in every sector, new each time you run this)
    24..27  sector index, big endian
    28..31  total sectors in the file, big endian
    32..511 filler

Usage:
    python3 make_placeholder.py /Volumes/<card>/NORDUMP.BIN          # 16 MB + log (DATAPLUS 4)

The DATAPLUS 4 BIOS only handles standard-capacity SD cards: use a card of
2 GB or less, formatted FAT16. A freshly formatted card is best: the file is
then stored in one piece, but fragmentation is handled too.
"""
import argparse, os, secrets, struct, sys

TAG = b"EXWNORDUMP-SLOT1"
LOG_SECTORS = 16


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("path", help="where to write NORDUMP.BIN (root of the SD card)")
    ap.add_argument("--nor-mb", type=int, default=16,
                    help="NOR size to reserve in MB (default 16, DATAPLUS 4)")
    a = ap.parse_args()

    if os.path.basename(a.path).upper() != "NORDUMP.BIN":
        sys.exit("The file must be called NORDUMP.BIN (the payload opens that name).")
    total = a.nor_mb * 2048 + LOG_SECTORS
    nonce = secrets.token_bytes(8)
    filler = bytes(range(32, 256)) + bytes(range(0, 256))   # 480 bytes
    filler = filler[:480]
    with open(a.path, "wb") as f:
        buf = bytearray()
        for i in range(total):
            buf += TAG + nonce + struct.pack(">II", i, total) + filler
            if len(buf) >= 1 << 20:
                f.write(buf)
                buf.clear()
        f.write(buf)
        f.flush()
        os.fsync(f.fileno())
    print(f"Wrote {a.path}: {total} sectors ({total * 512} bytes), nonce {nonce.hex()}")
    print("Now eject the card properly before putting it in the EX-word.")


if __name__ == "__main__":
    main()
