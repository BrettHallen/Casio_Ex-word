# Firmware patch route: scoping (XD-A4800 / CY104, read-only analysis)

Source: `XD-A4800/NOR/C104_NOR.BIN` (sha256 cb4be182…). No device was touched. Addresses are virtual (NOR offset + 0x80000000).

## 1. A safe flash-write path already exists in the firmware

The OS contains Casio's own NOR driver, used by the Test Menu "ROM ERASE / ROM WRITE" screens.

| What | Address | Notes |
|---|---|---|
| Driver blob in NOR | 0x80085d24 – 0x80086330 (0x60c bytes) | Copied to RAM before use, because NOR can't be read while it is being programmed |
| Copy + init | ~0x80086240 – 0x8008628e | Copies blob to RAM **0x8c003000**, sets flash base var **[0x8c008824] = 0xA0000000** |
| Call stubs | 0x800862b8 – 0x8008630c | Each stub jumps to the RAM copy (0x8c003000 + offset) |
| Reset / unlock (F0) | 0x80085d28 | |
| Status poll (DQ6 toggle / DQ5) | 0x80085da0 | |
| Read ID (AA/55/90) | 0x80085e10 | mfr @+0, device @+2, +0x1c, +0x1e: Spansion S29GL-style |
| **Chip erase (80/10)** | 0x80085ede | NEVER call this |
| Sector erase (AA/55/80/AA/55/30) | 0x80085f5c | |
| Program (write buffer, 32-byte aligned) | 0x80085fca | Used for mfr 0x01/0x04/0xC2 |
| Program, Toshiba variant | 0x8008616c | mfr 0x98 |
| Program, generic fallback | 0x800860b6 | other mfrs |
| Test-menu write dispatcher | 0x800795ae | Picks routine by manufacturer ID |

Command set: AMD/Spansion, 16-bit bus, unlock at base+0xAAA / base+0x554. Interrupts are blocked (SR.BL) during each operation.

**Plan:** our own UPDADN module (we already run these from the Test Menu, from RAM at 0x8c190000) copies this driver from NOR into RAM at runtime and calls it. We reuse Casio's proven code without putting any Casio bytes in the repo.

## 2. Recovery net

- **BIOS (NOR 0x00000–0x1FFFF) has its own SD + USB OS-update mode** (0x80006ae2: "SDCARD OSUPDATE … PUSH YAKU-KEY", loads UPDADN?.BIN). It needs nothing from the OS region.
- At boot (0x800007f0) the BIOS enters that mode if (a) the R header at 0x1FF80 fails its check (0x80000186: "CASIODICS04" + 'R' + 126-byte sum), or (b) the retained flag at 0xFD800420 reads 0xCA04 (set by the OS to request update mode).
- The BIOS does **not** checksum the OS body. A patch that crashes the OS early would boot-loop with no automatic fallback. Hence the rules below.

**Safety rules**
1. Never write NOR 0x00000–0x1FFFF (BIOS + R header). Never call chip erase.
2. Only patch things reached *after* the OS is up (menu/plugins), so the Test Menu → OS UPDATE stays reachable to restore.
3. Before any write, the module verifies the target sector bytes match C104_NOR.BIN, keeps a copy on SD, and re-reads after writing.
4. Spares only; XD-D5900MED stays stock. First write goes on the empty XD-D4850 (after dumping its own NOR) or a spare XD-A4800.
5. Last resort if both paths fail: desolder/clip the NOR and program it externally from the backup.

## 3. Patch approach: replace a built-in plugin

Correction to earlier notes: the 93 built-in plugins (cjNNNm, capNNN, dapNNN, ds1000) in NOR 0x468000–0xea4000 have **the same header as hello.d01, including load address 0x74000000 and size 0x8000**. Every image starts on an 8 KB boundary, so the OS maps a built-in plugin's NOR pages into the 0x74000000 window. The firmware has a working plugin loader; it just only takes built-ins, chosen by content code from the table at 0x8036bb10 (62 entries, `0x412` → `dap412`, no `0x700`; the official-ID list sits just before it at 0x8036b880).

So the least invasive patch is: **overwrite one rarely used built-in plugin slot with our own CASIODICPLUGIN10 image** (same name field, fits the slot). We change no OS code and leave the boot path alone. If our plugin crashes, only that menu item is affected.

Then make that plugin a small **SD loader**: it reads a .d01 or raw .bin from the SD card into RAM and jumps to it. After one flash write, development needs no more flashing.

## 4. Open questions / next steps

1. ~~**Flash ID + sector map (non-destructive):**~~ **Done** (`NOR_Probe/`): Spansion S29GL256P, 256 uniform 128 KB sectors, 32-byte write buffer. UPDADN probe that runs Read-ID + CFI query (98h) and logs mfr/device/sector layout to SD. This sends commands but erases or programs nothing. It tells us the erase-block size, which sets how much we rewrite around a slot.
2. Pick the sacrificial plugin: map dapNNN to a visible menu item via the table at ~0x36baf2 (a fun choice: the built-in calculator, replaced by the RPN calc).
3. Work out the plugin entry ABI by disassembling one small built-in (e.g. dap420, 16 KB slot).
4. Write the patcher UPDADN: verify → backup → erase sector → program → verify, with on-screen progress. Dry-run mode first (does everything except erase/program).
5. Check that the same driver and layout exist in the CY163 (B6800) and CY425 (D4850) firmware.
