# Reproduction playbook: bring up a new Casio EX-word model

How to repeat, on another EX-word, the process that was worked out on the **XD-A4800** (DATAPLUS 5,
CY104): dump the firmware, map the built-in dictionaries, and get your own code running from an SD card.

This is a **model-agnostic** guide. The flow is the same on every unit; what changes from model to model
is a short list of addresses and choices you have to **re-derive each time**. Every "⚠ per-model" box below
marks one of those. Everything else carries over unchanged.

> **Scope / safety.** Everything here was proven on the XD-A4800 and is expected to work on the DATAPLUS 5–7
> class (and the XD-D family) by re-deriving the per-model values. Before the one flash-write step you need a
> **verified NOR backup** of that exact unit — it is the only recovery net. Do destructive steps on **spare**
> units only; keep the XD-D5900MED stock. The tools never write flash except the single patch step, which is
> gated behind an explicit key-hold.

---

## What carries over vs. what is per-model

| Carries over (same on every unit so far) | Per-model (must be re-derived each time) |
|---|---|
| The whole ordered sequence below | NOR layout: region offsets (B/A/R headers), plugin area start |
| The toolchain (`gcc-sh-elf`, elf2d01, libexword) | The **plugin lookup table** address (`0x36BB10` on CY104) and whether it has a `0x700` entry |
| The Test-Menu OS-UPDATE launch mechanism (`UPDADN?.BIN`) | The **chosen patchable plugin slot** (`cj136m` on CY104) and its NOR offset + sector |
| The BIOS SD/FAT routines, found by **signature** (not fixed address) | The flash **part** (Spansion S29GL256P on CY104) — re-probe for sector size and write-buffer |
| The plugin ABI (map at `0x70000000`, entry `+0x80`, RAM window `0x74000000`, syscall table) | BIOS CRC + R-header model code (used as a guard so a payload refuses the wrong unit) |
| The SD-loader → launcher → programs model (no reflashing after step 6) | The owner-name/password RAM offsets (`0x8C0F8F78` / `0x8C0F8F93` on CY104, `0x8C153640` / `0x8C15365B` on CY468) |
| The dump/probe/patch **safety pattern** (verify → back up → act → re-read) | The **generation gate**: whether this unit's firmware even lets homebrew run this way |

**The single most important per-model question is generation.** Our SD-boot route is confirmed on the
DP5–DP7 class (homebrew/SD-boot works). The add-in (`.d01`) launch path is gated differently per firmware
variant and is *not* needed — we sidestep it by patching a built-in plugin slot. If a new model's firmware
turns out to block even the built-in-plugin route, that is a research step of its own, not a config change.

---

## The sequence

### 0. Toolchain (one-time, carries over)

```sh
sudo apt install gcc-sh-elf binutils-sh-elf       # Ubuntu 24.04 = gcc 13.2; on a Mac use an Ubuntu container
# elf2d01 from brijohn/buildscripts; libexword from github.com/BrettHallen/libexword
```
CPU is **SH-4A, big-endian**, images map at vaddr `0x80000000`. Capstone: `CS_ARCH_SH,
CS_MODE_SH4|CS_MODE_BIG_ENDIAN`. Ghidra import: SuperH4 : BE : 32 : default, base `0x80000000`.

### 1. USB contact — libexword (carries over)

Confirm you can talk to the unit over USB before anything else. `exword` (from the fork) lists model,
capacity and installed content. This also tells you the external model code and, later, lets you `dict
auth` / `dict decrypt` add-ins. Note: over OBEX only UPPERCASE `\\drv0` dirs are enterable, so USB is a
contact/verification check here, not the dump path.

⚠ **Per-model:** record the external model code, BIOS/OS dates (Model popup: hold **戻る/リスト** +
**▲▲ページ送り**, then **電源** ~5 s), and DATAPLUS generation. These decide which reference images and
header spellings apply.

### 2. NOR dump + SHA-256 — `NOR_Dumper3/` (mechanism carries over; expect per-model probing)

Full read-only copy of NOR to SD via Test Menu → `8 OS UPDATE`. See `NOR_Dumper3/README.md` for the exact
card prep (`make_placeholder.py`), launch combo and split/verify (`split_dump.py`). The payload calls the
**BIOS's own** SD+FAT code — located by **masked signatures** (`updadn/bios_sigs.h`), so it adapts to
shifted addresses automatically.

- **First run with no `NORDUMP.BIN` on the card**: the payload lists which BIOS routines it found and stops
  before touching anything. This is the per-model check — if a routine is missing/ambiguous it won't write.
- Keep the resulting image out of the public repo (policy: `*/NOR/*.BIN` gitignored; commit only the
  SHA-256 + logs). The verified hash is your recovery baseline.

⚠ **Per-model:** BIOS signatures may need regenerating (`tools/gensigs.py`) from a reference image of the
right generation if the unit's BIOS is newer than any on file (our B6800/D4850 BIOS were). Reference NOR
images: github.com/dictdump/dictdump (CY102/113/126 = DP5; CY167/197 = DP6; CY405/413 = XD-D). Header
spelling differs (`CASIO CY10x` vs `CY10x2`); ship both `UPDADN2.BIN` + `UPDADN3.BIN`. DATAPLUS 4 L-series
(`LY80x`, 16 MB, different SD hardware) needs a separate payload.

### 3. Map the built-in dictionaries → plugin slots (carries over; data is per-model)

Once you have code running you can map names to slots (this needs step 6 first in practice, but it is a
per-model data-gathering task, so plan for it here). On the XD-A4800 this was `MAPPER4` dumping each
folder's label graphics + `modelcfg`, decoded offline. Result for CY104:
`XD-A4800/Dictionary_Map/DICTIONARY_MAP.md`.

Key facts that carry over: content folders are `\\data0\cjNNN`; `modelcfg` (NOR, `0x463000` on CY104) maps
`cjNNN` content → `capNNN`/`cjNNNm` plugin; a plugin used by **only one** dictionary is safe to overwrite.

⚠ **Per-model:** the folder→plugin map is entirely unit-specific. You must dump it per model to find the
single-use slots. (On CY104 the single-use slots were `cj136m`, `cap026`, `cap034`, `cap035`, `cj131m`, and
others.)

### 4. Flash ID / CFI probe — `NOR_Probe/` (mechanism carries over; result is per-model)

Query-only (sends only `F0`, `AA 55 90`, `98`), runs from RAM with interrupts blocked, restores read mode
and verifies the NOR is unchanged. See `NOR_Probe/README.md`. Tells you manufacturer/device ID, sector
layout, write-buffer size and protection bits — all of which the patcher needs.

⚠ **Per-model:** the chip and its geometry. CY104 = **Spansion S29GL256P**, 32 MB, 256 × 128 KB uniform
sectors, 32-byte write buffer, all unlocked. A different part changes erase-block size and the program
routine the patcher picks.

### 5. Pick a patchable plugin slot (per-model decision)

From steps 3–4, choose one **single-use built-in plugin** whose whole image sits inside one erase sector and
that you're willing to lose the dictionary for. The patch replaces that `.dca` with your own
`CASIODICPLUGIN10` image.

Why this works (carries over): the OS maps built-in plugins into the same `0x74000000` window add-ins would
use, so a built-in slot runs arbitrary plugin code. The add-in (`dicapl`/`.d01`) path is gated per firmware
and is **not** used.

⚠ **Per-model:** the plugin lookup table address (`0x36BB10` on CY104, no `0x700` entry), the plugin
directory (`0x460000`), and the slot's NOR offset + sector (cj136m = `0x4A8000`, sector `0x4A0000` on CY104).
Re-derive these from the new dump; never reuse CY104 addresses.

### 6. Patch the slot with the SD loader — `NOR_Patch/` (one flash write)

The only step that writes flash. It reuses **Casio's own NOR driver** (copied from NOR to RAM at runtime —
no Casio bytes in the repo) and erases exactly one sector. Guards: BIOS CRC + model code must match, the
`sys0` entry and the rest of the sector must match your verified dump, the slot must hold a plugin, and
`PATCH.BIN` must be a valid plugin image. It backs the sector up to `PATCHLOG.BIN` on the card and re-reads
it **before** erasing. **Dry-run build first**, then the write build (hold 訳/決定 3 s). Undo =
`tools/make_restore.py`. Full steps: `NOR_Patch/README.md`.

Flash **SDLOAD** into the chosen slot. After this one write, no more flashing is ever needed — new programs
are just files on the card.

⚠ **Per-model:** the patcher's target table (slot offset/size/sector, model-CRC guard) must be set for the
new unit. The recovery net (Test Menu OS-UPDATE reachable, BIOS/boot untouched) carries over as long as you
obey the rule: **never write NOR `0x0`–`0x1FFFF`, never chip-erase, only patch post-boot code.**

### 7. Homebrew Launcher + programs — `homebrew/` (carries over)

Copy `homebrew/hbl/sdcard/` to the card root and open the patched dictionary. SDLOAD loads `\\crd0\SDBOOT.BIN`
(the launcher `HBL`), which lists `\\crd0\HOMEBREW\*.BIN` — cursor to choose, 訳/決定 to run; programs
return to the list. Included: DEMO, SNAKE, KEYVIEW, WHOAMI, NAMESET, RSTNAME. Program format (plain SDBOOT
image, entry at `0x74000810`, size limits) is in `homebrew/sdload/README.md`.

The **plugin ABI** carries over: map `0x70000000`, entry `+0x80`, RAM window `0x74000000` (0x8000),
syscall dispatcher at `[0x74000000]`, file API 0x37 open / 0x38 close / 0x3A size / 0x3C read, return `-2`
to exit. `ocbwb`+`icbi` per 32-byte line on any code you load into RAM.

⚠ **Per-model:** the key-scan map (which `KEYSC` word/bit is each key) was measured with KEYVIEW on the
A4800; re-run KEYVIEW on a new model if keys behave differently. Backlight/wake syscall addresses are also
per-model.

### 8. Owner-name / password tools (optional; offsets are per-model)

For a second-hand unit with an unknown owner-name password: **WHOAMI** reveals the name + 4-digit password
by reading live RAM; **NAMESET** sets the name (even with spaces/lowercase, which the official menu can't);
**RSTNAME** restores. All three support CY104 and CY468 and refuse elsewhere (`ossave.h`, `whoami.c`). Mechanism (carries over): the name's working copy and the 4 password digits sit next
to each other in live RAM. See `XD-A4800/NOR_findings/owner_name.md`.

⚠ **Per-model:** the RAM offsets. On CY104 the name copy is at `0x8C0F8F78` and the password at
`0x8C0F8F93`; on CY468 they are `0x8C153640` and `0x8C15365B`. Without a RAM dump, find the pointers to the
`funcset.dat` path string in the NOR dump: the owner-record address sits next to them (name +0x4C, password +0x67).
Or re-find them per model with a read-only RAM dump (MEMDUMP-style) — the password is the lone
4-digit ASCII run near the name copy.

---

## Quick checklist for a new unit

1. USB contact (libexword); record model code + BIOS/OS dates + generation.
2. NOR dump (run `NOR_Dumper3` with no placeholder first to confirm BIOS routines); verify + record SHA-256.
3. Flash ID/CFI probe (`NOR_Probe`); record part + sector size + write-buffer.
4. From the dump: find plugin lookup table, plugin directory, and a single-use plugin slot (offset + sector).
5. Set those per-model values in `NOR_Patch`'s target table + model-CRC guard.
6. Dry-run patch → verify backup → write patch (SDLOAD into the slot).
7. Copy `homebrew/hbl/sdcard/`; open the patched dictionary; confirm the launcher + a demo run.
8. (Map dictionaries with MAPPER; re-run KEYVIEW if keys differ; owner-name tools if wanted.)

## Recovery (carries over)

The BIOS has its own SD/USB OS-update mode and does not checksum the OS body, so a bad OS-region patch can
boot-loop with **no** automatic fallback — which is why the rules above forbid touching the BIOS/boot region.
As long as they're obeyed, the unit still boots and the Test Menu → OS UPDATE stays reachable to run
`make_restore.py` and put the original sector back byte-exact. Last resort: external NOR programming from the
verified backup.

## Source docs

- `NOR_Dumper3/README.md`, `NOR_Probe/README.md`, `NOR_Patch/README.md`, `homebrew/sdload/README.md`,
  `homebrew/hbl/README.md`
- `XD-A4800/NOR_findings/firmware_patch_scoping.md` (flash-write path + recovery net), `code_execution_milestone.md`,
  `owner_name.md`, `addin_loader_RE.md`
- `XD-A4800/Dictionary_Map/DICTIONARY_MAP.md`
