# XD-N4800 (DATAPLUS 7)

## Firmware
- Model No. CY468
- BIOS Ver. 01.01 2013/01/10 09:02
- OS Ver. 01.01 2013/01/10 09:05
- APL Ver. 01.00 2013/01/10 09:08
- DATA1 Ver. 01.00 2012/12/20 10:27

## Getting homebrew running

Goal: the same result as on the [XD-A4800](../XD-A4800): one built-in dictionary slot holds **SDLOAD**, and opening
that dictionary starts the **Homebrew Launcher** from the SD card. The playbook is
[`REPRODUCTION_GUIDE.md`](../REPRODUCTION_GUIDE.md); this page is the XD-N4800 version of it.

**Status (2026-12-22):**

- **Add-ins run on this unit.** The HELLO add-in ran once libexword was fixed (`_crypt()` in `src/dict.c` used
  `long`, 8 bytes on a 64-bit Mac, which corrupted every `.htm` uploaded by `dict install`). That bug, not a lock on
  the device, is why add-ins bounced before. A plain add-in is now the easiest way to run code here; the NOR patch is optional.
- **Firmware dumped** with the stock NDUMP add-in (`addin/NDUMP`). A version with a progress display is in
  [`homebrew/ndump`](../homebrew/ndump) and works on this unit (32 MB in 29 seconds, 2026-12-25). `NOR/C468_NOR.BIN` stays local (never commit it);
  its hash is in [`NOR/SHA256SUMS.txt`](NOR/SHA256SUMS.txt). 32 MB, R header `CASIODICS04R` model `C468`,
  BIOS CRC32 (0-0x1F000) `CAE0C5CF`, PVOS 7.00 and 7.10.
- **OS UPDATE header differs from DP5/DP6:** the Test Menu loader wants `CASIO CY46x ADDIN MODULE FOR RELEASE ROM`.
  That is why the `CY10x` files failed with `NOW LOADING UPDATE MODULE 0:1 - FAILED` (the `0:` is the card slot).
  Build N4800 updaters with `make UNIT=c468 HDR=CY46X ...`.
- All 8 BIOS SD/FAT signatures that NOR_Dumper uses are found in the C468 BIOS. The sys0 layout is the same as the
  XD-D generation (directory at 0x460000, modelcfg.bin at 0x464200).
- **Plugin slots:** cj136m (used on the XD-A4800) is not a single-use slot here. The full candidate list is in
  [`NOR/SLOTS.txt`](NOR/SLOTS.txt). Builds are ready in `../NOR_Patch/sdcard/c468/` for cj371m (化学反応式), cap035
  (cj013 カタカナ語), cap026 (cj109 NHK アクセント) and cap034 (cj179 コロケーション). The PC harness patched cj371m in a copy of the
  dump: one sector erased, everything else unchanged. None of these has been run on the unit; a write still needs Brett's go-ahead.
- **SD loader as an add-in (no flash write) WORKS:** [`homebrew/SDLDR`](../homebrew/SDLDR) packages SDLOAD as an add-in (`dicapl="700"`,
  `sdldr.d01`, built with `-DSLOT_LABEL='"add-in"'`). Install it with `dict install SDLDR` and open it with the
  Homebrew Launcher files on the SD card in slot 1. The `.d01` must be named after the add-in id in lower case
  (`sdldr.d01` for `SDLDR`); with any other name the add-in bounces straight back to the Library.
- **Small touch panel:** how the OS draws on it and reads it is in [`NOR_findings/sub_screen.md`](NOR_findings/sub_screen.md), with a
  test program (`SUBSCR`). Its first version worked on the unit. The current one, which also covers the XD-B and XD-D, still needs a run here.

The phases below were written before any of this was known and are kept for reference.

### What we already know without touching the unit

There is no XD-N reference image anywhere public, so these are checked against the nearest ones: the XD-D generation
(dictdump CY405 XD-D10000, CY413 XD-D7300, CY436 E-D800), which is one year older than the N4800.

| Item | XD-A4800 (CY104) | XD-D generation (CY405/413/436) | XD-N4800 (CY468) |
|---|---|---|---|
| Test Menu OS-UPDATE header | `CASIO CY10x ADDIN…` | same, all three | **`CASIO CY46x ADDIN…`** (from the dump) |
| UPDADN load / entry | `0x8C18FF80` / `0x8C190000` | same | expected same |
| BIOS SD/FAT routines (8 signatures) | found | all 8 found uniquely in each BIOS, incl. CY436's newer build (CRC `BC8DABEE`) | all 8 found (BIOS CRC `CAE0C5CF`) |
| NOR size / R header | 32 MB, `CASIODICS04R` | 32 MB, `CASIODICS04R` | 32 MB, `CASIODICS04R` `C468` |
| PVOS | 6.00 | 6.00 + 7.00 | 7.00 + 7.10 |
| Hardware registers (LCD `0xB4000000`, keys `0xA44B0000`, SDHI `0xA4CF0000`, RTC) | used by our tools | same literals in BIOS/boot code | expected same |
| sys0 directory | `0x460000` | `0x460000` | expected same; `find_slots.py` checks |
| modelcfg.bin | `0x463000` | moves (`0x462C00`–`0x463E00`) | read from the directory |
| Built-in plugin names | `cjNNNm`, `capNNN` | CY405 `cjNNNm`; CY436 `czNNNm`, `capZNN` | unknown until dumped |
| Plugin format | `CASIODICPLUGIN10`, code `0x70000000`, RAM `0x74000000` | identical header | expected same |

What has to be re-derived on this unit: the NOR dump and its SHA-256, the flash chip (NOR_Probe), the plugin slot and
its offsets, the dictionary names behind the slots, and later the owner-name RAM offsets and the key map.

Two things differ from the A4800 in practice:
- **Two microSD slots.** The BIOS update code drives one SD controller. If the payload reports no card / mount
  failure, power off and move the card to the other slot.
- **Add-ins might just work.** The community reports "two types of DATAPLUS 7": the XD-N6500 runs homebrew add-ins.
  Testing that costs nothing (step 0).

### Phase 1: read-only (no flash writes)

**Step 0 (optional, no risk): try a homebrew add-in.** Install the brain-hackers HELLO add-in
([`addin/HELLO/`](addin/HELLO): exword-template v1.1 prebuilt `hello.d01` + `infodp5.htm`/`infogt5.htm`, all CRLF)
over USB with libexword, as on the other units: `cd XD-N4800/addin`, then `exword` → `connect` → `dict install HELLO`.
Open it from the Library. If it runs, this unit has the add-in loader and the NOR patch
isn't needed for simple programs. If it shows 読み込み中です and returns, it's gated like our other units.

**Step 1: NOR dump** (`NOR_Dumper/`, the same payload used on the XD-A4800).
1. FAT32 card, 32 GB or less. Copy `NOR_Dumper/sdcard/UPDADN2.BIN` and `UPDADN3.BIN` to the root, and nothing else
   named `UPDADN*`.
2. `python3 NOR_Dumper/tools/make_placeholder.py "/Volumes/NO NAME/NORDUMP.BIN"` (32 MB). Eject properly.
3. Unit off, card in. Hold **戻る/リスト** + **▲▲ページ送り**, then hold **電源** ~5 s. At the MODEL popup press
   **▶ ▶ 訳/決定**. Choose **OS UPDATE** (item 8 on the A4800; take the item called OS UPDATE if the number differs).
4. Expect: `not a BIOS we have a reference image for; searching by signature`, then **all routines found**, then
   `R header: CASIODICS04R C468 size 0x…`. **Photograph this screen.**
   - Any routine missing or ambiguous: it stops, nothing written. Send me the photo.
   - It says the placeholder is too small (NOR bigger than 32 MB): press RESET, re-make it with `--nor-mb 64`, re-run.
   - Mount / NORDUMP.BIN not found: try the other card slot.
5. After the 15 s countdown (or hold 訳/決定) it writes ~32 MB in about 1.5 min. Photograph the `DONE` screen with
   the CRC32, then RESET.
6. On the Mac:
   ```sh
   python3 NOR_Dumper/tools/split_dump.py "/Volumes/NO NAME/NORDUMP.BIN" --out-dir XD-N4800/NOR
   ```
   CRC32 must match the screen and the log must say "CRC in log MATCHES". Save the SHA-256 it prints to
   `XD-N4800/NOR/SHA256SUMS.txt`. Keep `C468_NOR.BIN` out of commits.

**Step 2: flash chip probe** (`NOR_Probe/`, query only).
1. Remove the dumper's `UPDADN*.BIN`. Copy `NOR_Probe/sdcard/UPDADN2.BIN` + `UPDADN3.BIN`.
2. `python3 NOR_Probe/tools/make_flashid.py "/Volumes/NO NAME/FLASHID.BIN"`.
3. Test Menu → OS UPDATE. Takes a second. Photograph, RESET.
4. `python3 NOR_Probe/tools/read_flashid.py "/Volumes/NO NAME/FLASHID.BIN"`. On the A4800 this said Spansion
   S29GL256P, 256 × 128 KB, 32-byte buffer, unlocked. A different chip changes the patcher.

### Phase 2: from the dump (done on the PC, no device)

```sh
python3 NOR_Patch/tools/find_slots.py XD-N4800/NOR/C468_NOR.BIN
```
lists every plugin used by exactly one built-in dictionary that sits inside one erase sector. Then pick a slot
(preferably a dictionary you won't miss, as 類語例解辞典 was on the A4800 — it was still a single-use slot on the
XD-D10000), generate `NOR_Patch/updadn/unit_c468.h` with `--header … --targets <slot>`, build
`make UNIT=c468 TARGETS="<slot>"`, and run the PC harness against the dump (patch, restore, byte-identical).
Which dictionary a `cjNNN`/`czNNN` folder is can be read from the dump's menu data, or later with MAPPER once code runs.

### Phase 3: the one flash write (needs Brett's go-ahead)

Same as the A4800 (`NOR_Patch/README.md`): dry-run build first (checks + sector backup to `PATCHLOG.BIN`, never
writes), verify the backup against the dump, then the write build (hold 訳/決定 3 s) puts SDLOAD into the slot.
Then copy `homebrew/hbl/sdcard/` to the card and open the patched dictionary.

After that: re-run KEYVIEW if keys behave differently. WHOAMI, NAMESET and RSTNAME v5 support this unit
(older NAMESET/RSTNAME versions refuse to run on it): the owner record is at `0x8C1535F4` here (name
`0x8C153640`, password `0x8C15365B`), found in the C468 dump.

### Safety

Phase 1 never writes NOR. Phase 3 erases one 128 KB sector above `0x468000`, after checking the BIOS CRC, the R-header
model `C468`, the sys0 entry and the rest of the sector against the verified dump. Never write `0x0`–`0x1FFFF`;
the Test Menu stays reachable for a restore as long as that rule holds.
