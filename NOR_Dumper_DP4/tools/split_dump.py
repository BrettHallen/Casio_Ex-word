#!/usr/bin/env python3
"""
Split a NORDUMP.BIN written by the UPDADN2.BIN NOR dumper (v2.4) into the
NOR image and the text log, and check it.

Usage:
    python3 split_dump.py /Volumes/<card>/NORDUMP.BIN [--out-dir DIR]

Writes <model>_NOR.BIN and NORLOG.TXT and prints CRC32 (compare it with the
"CRC32 written" value on the EX-word's screen) and SHA-256.
"""
import argparse, hashlib, os, re, sys, zlib

TAG = b"EXWNORDUMP-SLOT1"
LOG_SECTORS = 16


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("path")
    ap.add_argument("--out-dir", default=".")
    a = ap.parse_args()

    data = open(a.path, "rb").read()
    if len(data) % 512:
        sys.exit("File size is not a multiple of 512.")
    total = len(data) // 512
    left = [i for i in range(total) if data[i * 512:i * 512 + 16] == TAG]
    if len(left) == total:
        sys.exit("Nothing was written: the file is still all placeholder.")

    log = data[(total - LOG_SECTORS) * 512:]
    if log[:16] == TAG:
        print("Warning: the log area was not written (the run stopped early?).")
        logtext = ""
    else:
        logtext = log.split(b"\0", 1)[0].decode("ascii", "replace")

    # NOR size and model from the log, else from the R header in the image
    m = re.search(r"Model (\w{4}), (\d+) bytes", logtext)
    if m:
        model, nor_len = m.group(1), int(m.group(2))
    else:
        nor_len = (total - LOG_SECTORS) * 512
        model = "UNKNOWN"
        for off in (0xff8c, 0x1ff8c):          # DP4 R header at 0xFF80, DP5+ at 0x1FF80
            cand = data[off:off + 4].decode("ascii", "replace")
            if data[off - 12:off - 3] == b"CASIODICS" and cand.isalnum():
                model = cand
                break
    nor = data[:nor_len]

    stale = [i for i in left if i < nor_len // 512]
    if stale:
        print(f"WARNING: {len(stale)} NOR sectors are still placeholder "
              f"(first at sector {stale[0]}): the dump is incomplete.")

    os.makedirs(a.out_dir, exist_ok=True)
    nor_path = os.path.join(a.out_dir, f"{model}_NOR.BIN")
    with open(nor_path, "wb") as f:
        f.write(nor)
    log_path = os.path.join(a.out_dir, "NORLOG.TXT")
    with open(log_path, "w", newline="") as f:
        f.write(logtext)

    print(f"{nor_path}: {len(nor)} bytes")
    print(f"  CRC32   {zlib.crc32(nor) & 0xffffffff:08X}   (compare with 'CRC32 written' on screen)")
    print(f"  SHA-256 {hashlib.sha256(nor).hexdigest()}")
    rh = 0xff80 if nor[0xff80:0xff89] == b"CASIODICS" else 0x1ff80
    print(f"  R header at 0x{rh:X}: {nor[rh:rh + 16]!r}")
    print(f"{log_path}: {len(logtext)} characters")
    m = re.search(r"CRC32 written: ([0-9A-F]{8})", logtext)
    if m:
        ok = int(m.group(1), 16) == zlib.crc32(nor) & 0xffffffff
        print("  CRC in log " + ("MATCHES the file." if ok else "DOES NOT MATCH the file!"))


if __name__ == "__main__":
    main()
