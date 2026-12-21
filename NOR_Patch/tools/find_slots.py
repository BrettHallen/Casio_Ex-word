#!/usr/bin/env python3
"""
List the built-in plugin slots of an EX-word NOR dump and say which ones NOR Patch
can safely take over. Works on any DATAPLUS 5-7 / XD-D / XD-N dump (CY1xx, CY4xx):
it reads the dump's own sys0 directory and modelcfg.bin, so no addresses are
hard-coded except the sys0 directory window (0x460000-0x463000, the same on every
CY-series image checked so far: CY102, CY104, CY405, CY413, CY436).

Usage:
    python3 find_slots.py C468_NOR.BIN                       # table of candidates
    python3 find_slots.py C468_NOR.BIN --all                 # every plugin, not just single-use
    python3 find_slots.py C468_NOR.BIN --header updadn/unit_c468.h --targets cz136m,capZ26
    python3 find_slots.py C468_NOR.BIN --sector-kb 128       # if NOR_Probe reports another size

A slot is a candidate when:
  - its plugin is used by exactly ONE built-in dictionary in modelcfg.bin,
  - the whole .dca lies inside one erase sector, at or above the plugin area,
  - it starts with a CASIODICPLUGIN10 header.
Sector neighbours are listed: two candidates in one sector can't be patched together.

--header writes the per-unit header nor_patch.c includes for a non-C104 build
(BIOS CRC, R-header model, sector size and one block per chosen target, with the
"CRC outside the slot" value computed exactly the way the payload computes it).
Read-only: the dump is never modified. No firmware bytes are copied into the header.
"""
import argparse, hashlib, re, struct, sys, zlib

FS_DIR_START, FS_DIR_END = 0x460000, 0x463000
MIN_PATCH_OFF = 0x468000


def sys0_dir(nor):
    """{name: (addr, size)} from the sys0 directory (32-byte records, 0xffff at +16)."""
    out = {}
    for o in range(FS_DIR_START, FS_DIR_END, 16):
        e = nor[o:o + 32]
        if len(e) < 32 or e[16:18] != b"\xff\xff":
            continue
        name = e[:16].split(b"\0")[0]
        if not name or b"\\" in name or not all(0x20 < c < 0x7f for c in name):
            continue
        addr, size = struct.unpack(">II", e[20:28])
        if 0 < addr < len(nor) and 0 < size < 0x400000:
            out.setdefault(name.decode(), (addr, size))
    return out


def modelcfg_users(blob, plugins):
    """Map plugin -> [content folders] from modelcfg.bin.
    Records hold one or more 8-byte content fields ("NN" + 'cjNNN'/'czNNN' + NUL)
    followed by the plugin name; tokenise and attach contents to the next plugin."""
    users, pending = {}, []
    for m in re.finditer(rb"[\x21-\x7e]{4,15}(?=\x00)", blob):
        tok = m.group().decode()
        c = re.fullmatch(r"\d\d([a-z]{2}[0-9A-Za-z]{3})", tok)
        if c:
            pending.append(c.group(1))
        elif tok in plugins:
            if pending:
                users.setdefault(tok, []).extend(pending)
            pending = []
    return users


def crc_outside(nor, sect, sect_size, addr, size):
    s = nor[sect:sect + sect_size]
    off = addr - sect
    c = zlib.crc32(s[:off])
    return zlib.crc32(s[off + size:], c) & 0xffffffff


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("nor")
    ap.add_argument("--all", action="store_true", help="list every plugin, not only candidates")
    ap.add_argument("--sector-kb", type=int, default=128, help="erase sector size (NOR_Probe), default 128")
    ap.add_argument("--header", help="write a per-unit header for nor_patch.c")
    ap.add_argument("--targets", default="", help="comma-separated plugin names for --header")
    a = ap.parse_args()

    nor = open(a.nor, "rb").read()
    sect_size = a.sector_kb * 1024
    rh = nor[0x1ff80:0x1ffa0]
    model = rh[12:16].decode("ascii", "replace")
    bios_crc = zlib.crc32(nor[:0x1f000]) & 0xffffffff
    print(f"{a.nor}: {len(nor):#x} bytes, sha256 {hashlib.sha256(nor).hexdigest()}")
    print(f"R header {rh[:12].decode('ascii', 'replace')} model {model}, BIOS CRC32 0-1F000 {bios_crc:08X}")
    pvos = sorted(set(re.findall(rb"CASIOPVOS\d{3}", nor[:0x260000])))
    print("PVOS in boot area:", ", ".join(p.decode() for p in pvos) or "none")

    files = sys0_dir(nor)
    plugins = {n[:-4]: v for n, v in files.items() if n.endswith(".dca")}
    if "modelcfg.bin" not in files:
        sys.exit("No modelcfg.bin in the sys0 directory: not a CY-series dump, or the layout moved.")
    ma, ms = files["modelcfg.bin"]
    users = modelcfg_users(nor[ma:ma + ms], plugins)
    print(f"sys0: {len(files)} files, {len(plugins)} plugins (.dca); modelcfg.bin at {ma:#x} ({ms:#x} bytes)")

    by_sector = {}
    for n, (ad, sz) in files.items():
        by_sector.setdefault(ad & ~(sect_size - 1), []).append(n)

    rows = []
    for name, (addr, size) in sorted(plugins.items(), key=lambda kv: kv[1][0]):
        sect = addr & ~(sect_size - 1)
        u = users.get(name, [])
        hdr_ok = nor[addr:addr + 16] == b"CASIODICPLUGIN10"
        fits = addr + size <= sect + sect_size and sect >= MIN_PATCH_OFF
        cand = len(u) == 1 and hdr_ok and fits
        rows.append((cand, name, addr, size, sect, u, hdr_ok, fits))

    print(f"\n{'plugin':8} {'NOR':>9} {'size':>7} {'sector':>9}  users  content    sector shared with")
    for cand, name, addr, size, sect, u, hdr_ok, fits in rows:
        if not (cand or a.all):
            continue
        others = [x for x in by_sector[sect] if x != name + ".dca"]
        flag = "*" if cand else " "
        note = "" if hdr_ok else " (no plugin header)"
        note += "" if fits else " (crosses sector / below plugin area)"
        print(f"{flag}{name:7} {addr:#09x} {size:#07x} {sect:#09x}  {len(u):5}  "
              f"{','.join(u[:3]) or '-':10} {', '.join(others[:4])}{' …' if len(others) > 4 else ''}{note}")
    print("\n* = candidate (single-use, one sector, plugin header). Content folder -> dictionary name:")
    print("  run MAPPER on the unit, or read the folder's title graphics, before choosing.")

    if a.header:
        want = [t for t in a.targets.split(",") if t]
        if not want:
            sys.exit("--header needs --targets name[,name...]")
        lines = [
            f"/* Generated by tools/find_slots.py from the verified {model} dump",
            f" * (sha256 {hashlib.sha256(nor).hexdigest()}).",
            " * Per-unit values for nor_patch.c: guard + one block per target. No firmware bytes. */",
            f'#define UNIT_MODEL     "{model}"',
            f"#define UNIT_BIOS_CRC  0x{bios_crc:08X}UL",
            f'#define UNIT_RSIG      "{rh[:12].decode()}"',
            f"#define SECT_SIZE      0x{sect_size:X}UL",
            f'#define UNIT_HALT      "This build is only for {model}. Nothing written."',
        ]
        first = True
        for t in want:
            row = next((r for r in rows if r[1] == t), None)
            if row is None:
                sys.exit(f"{t}: not a plugin in this dump")
            cand, name, addr, size, sect, u, hdr_ok, fits = row
            if not (hdr_ok and fits):
                sys.exit(f"{t}: not patchable (header {hdr_ok}, fits {fits})")
            if len(u) != 1:
                print(f"warning: {t} is used by {len(u)} dictionaries: {', '.join(u)}", file=sys.stderr)
            lines += [
                f"#{'if' if first else 'elif'} defined(TGT_{name})   /* plugin of {','.join(u) or 'nothing in modelcfg'} */",
                f'#define TGT_NAME      "{name}.dca"',
                f"#define TGT_ADDR      0x{addr:08x}UL",
                f"#define TGT_SIZE      0x{size:08x}UL",
                f"#define TGT_SECT      0x{sect:08x}UL",
                f"#define TGT_CRC_OUT   0x{crc_outside(nor, sect, sect_size, addr, size):08X}UL",
            ]
            first = False
        lines += ["#else", '#error "unknown target for this unit: build with -DTGT_<name>"', "#endif", ""]
        open(a.header, "w").write("\n".join(lines))
        print(f"\nWrote {a.header} ({', '.join(want)})")


if __name__ == "__main__":
    main()
