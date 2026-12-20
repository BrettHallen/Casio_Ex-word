#!/usr/bin/env python3
"""
Read PATCHLOG.BIN after a NOR Patch run: prints the log, saves PATCHLOG.TXT and
the 128 KB backup of the original flash sector (SECTOR_<addr>.BIN), and checks
the backup against your verified NOR dump if you give it.

Usage:
    python3 read_patchlog.py "/Volumes/NO NAME/PATCHLOG.BIN" [--nor C104_NOR.BIN] [--out-dir DIR]
"""
import argparse, hashlib, os, re, sys, zlib

TAG = b"EXWNORDUMP-SLOT1"
SECT_SIZE = 0x20000


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("path")
    ap.add_argument("--nor")
    ap.add_argument("--out-dir")
    a = ap.parse_args()
    data = open(a.path, "rb").read()
    if len(data) != 272 * 512:
        sys.exit("Unexpected size: not a PATCHLOG.BIN.")
    backup, log = data[:SECT_SIZE], data[SECT_SIZE:]
    out = a.out_dir or os.path.dirname(os.path.abspath(a.path))
    sect = 0xE00000                       # v1.0 logs (dap412) don't name the sector
    if log[:16] == TAG:
        print("Log area not written (the run stopped before the end, or never started).")
    else:
        text = log.split(b"\0", 1)[0].decode("ascii", "replace")
        print(text)
        m = re.search(r"sector 0x([0-9A-F]+)", text)
        if m:
            sect = int(m.group(1), 16)
        with open(os.path.join(out, "PATCHLOG.TXT"), "w", newline="") as f:
            f.write(text)
    if backup[:16] == TAG:
        print("Backup area not written.")
        return
    bp = os.path.join(out, f"SECTOR_{sect:06X}.BIN")
    with open(bp, "wb") as f:
        f.write(backup)
    print(f"Backup: {bp}  CRC32 {zlib.crc32(backup) & 0xffffffff:08X}  sha256 {hashlib.sha256(backup).hexdigest()[:16]}...")
    if a.nor:
        nor = open(a.nor, "rb").read()
        same = nor[sect:sect + SECT_SIZE] == backup
        print("Backup " + ("MATCHES" if same else "DIFFERS FROM") + f" the dump's sector 0x{sect:06X}.")


if __name__ == "__main__":
    main()
