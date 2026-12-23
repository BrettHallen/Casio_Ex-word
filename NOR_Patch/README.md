# NOR Patch v1.1: run our own plugin on the XD-A4800 by replacing a built-in one

Second step of the firmware-patch route (scoping: `../XD-A4800/NOR_findings/firmware_patch_scoping.md`; chip: Spansion S29GL256P, from `../NOR_Probe/`).

> **Try the SDLDR add-in first.** It starts the same launcher with no flash write and works on the XD-N4800. See the
> [main README](../README.md#running-homebrew-sdldr--homebrew-launcher). The add-in failures described below were most likely
> caused by a libexword bug fixed on 2026-12-22. Add-ins haven't been re-tested on the XD-A4800 since.

## Quick start (XD-A4800 / CY104)

The whole path to run homebrew on this unit:

1. **Patch once.** Flash **SDLOAD** into the unused `cj136m` plugin slot (the 類語例解辞典 dictionary) using the
   Test Menu OS-UPDATE steps below. This is the only step that writes flash, and it erases just one 128 KB sector.
2. **Copy the SD card.** Put the contents of `../homebrew/hbl/sdcard/` on the card root: the **Homebrew Launcher**
   (`SDBOOT.BIN`) plus the programs in `HOMEBREW/`.
3. **Run.** Open **類語例解辞典** on the device. SDLOAD loads the launcher, which lists `\crd0\HOMEBREW\*.BIN` —
   cursor up/down to choose, 訳/決定 to run. A program returns to the list when it exits.

Included programs: **DEMO** (graphics), **SNAKE**, **KEYVIEW** (key-code viewer), **WHOAMI** (owner name +
password), **NAMESET** (set the owner name), **RSTNAME** (restore the name backup). Add your own by dropping a
`HOMEBREW/<NAME>.BIN` on the card (format in `../homebrew/sdload/README.md`). Launcher details: `../homebrew/hbl/README.md`.

## Why add-ins bounce, and what this does about it

When an item is launched, the OS function at `0x8026E3EC` picks its plugin like this:
1. If the item's record names a plugin, it uses that name. Built-in dictionaries get theirs from the model's `modelcfg` list (NOR `0x463000`), e.g. `cj010` → `cap004`.
2. Otherwise it takes the item's **content code** and looks it up in the table at NOR `0x36BB10`. `0x412` → `dap412`, `0x401` → `dap401`, `0x1000` → `ds1000`, and so on. The OS then opens `\\sys0\sys_bin\<name>.dca`.
3. If the code isn't in the table, it returns -1 and nothing runs.

The descriptor sets the content code: `dicapl="412"` gives `0x412`. The `addin="ON"` handler (`0x802721FA`) only sets codes `0x401…` for a hard-coded list of official IDs (TS006, TS007, …), and it never stores or opens the `.d01` file name. **The table has no `0x700`**, the code every homebrew add-in uses, so on this firmware they have nothing to run and bounce straight back.

The built-in plugins are files in the internal `sys0` file system, in the same format as `hello.d01` (magic, `*(u16*)(hdr+0x22)==0`, code at 0x70000000, RAM at 0x74000000). The CY104's built-in content uses only `cap###`/`cj###m` plugins; **no built-in content uses any `dap###`**.

NOR Patch overwrites one built-in plugin file (a single slot, inside one 128 KB erase sector) with a plugin image from the SD card. The working setup is **`cj136m`** (used only by 類語例解辞典) holding **SDLOAD** (`../homebrew/sdload/`), which then runs any program you put on the card as `SDBOOT.BIN`. See `../XD-A4800/NOR_findings/code_execution_milestone.md`.

## Targets (v1.1)

Prebuilt in this repo: `sdcard/cj136m/` (the working target) and `sdcard/dap412/` (kept to restore dap412, which still holds the test plugin BARE412 on the XD-A4800). The other targets still build with `make`. Each lies inside a single 128 KB sector and is checked against the verified dump the same way.

| Target | NOR | Size | Sector | Used by |
|---|---|---|---|---|
| `dap412` | 0xE02000 | 0x179C8 | 0xE00000 | add-in content with `dicapl="412"` only (patched with BARE412 on 2026-12-20; HL412 still bounced) |
| `cap026` | 0x61A000 | 0x4BFC | 0x600000 | built-in dictionary `cj109` only |
| `cap034` | 0x62E000 | 0x5E3C | 0x620000 | built-in dictionary `cj179` only |
| `cap035` | 0x634000 | 0x4CDE | 0x620000 | built-in dictionary `cj013` only |
| `cj136m` | 0x4A8000 | 0x5A4C | 0x4A0000 | built-in dictionary `cj136` 類語例解辞典 only (**holds SDLOAD on the XD-A4800**) |

`cap034` and `cap035` share a sector, so patch only one of them at a time: the CRC check refuses the second until the first is restored. Undo for any target: `python3 tools/make_restore.py C104_NOR.BIN "/Volumes/NO NAME/PATCH.BIN" --target <target>`, then run that target's write build.

## Other units (XD-N4800 and later)

The payload itself is unit-agnostic except for its guard and target table, which v1.1 hard-codes for the C104.
For another unit, generate both from **that unit's verified NOR dump**:

```sh
python3 tools/find_slots.py ../XD-N4800/NOR/C468_NOR.BIN            # list single-use plugin slots
python3 tools/find_slots.py ../XD-N4800/NOR/C468_NOR.BIN \
        --header updadn/unit_c468.h --targets <slot>[,<slot>...]       # [--sector-kb N from NOR_Probe]
make UNIT=c468 TARGETS="<slot>"                                        # -> sdcard/c468/<slot>/{dryrun,write}/
make test UNIT=c468 TGT=<slot>                                         # PC harness against the C468 dump
```

`find_slots.py` reads the dump's own `sys0` directory (`0x460000`) and `modelcfg.bin`, so it needs no per-model
addresses. It marks a slot as a candidate when its plugin is used by exactly one built-in dictionary, sits inside one
erase sector above the plugin area, and starts with a plugin header. The header it writes holds the BIOS CRC, R-header
model, sector size, and per target the NOR offset, size, sector and "CRC outside the slot", computed the same way the
payload does. On the XD-A4800 dump it reproduces the v1.1 table exactly. The default build (no `UNIT=`) is unchanged
and bit-identical to v1.1. Undo on another unit: `make_restore.py <dump> PATCH.BIN --target <slot> --sha <its sha256>`.

## Safety

- Changes **only** erase the target's sector (e.g. `0x4A0000` for cj136m). It has no chip-erase command and never touches the BIOS, the OS or the boot path. If something goes wrong, the unit still boots and the Test Menu still works for a restore.
- Before any change it checks: BIOS CRC and R header (C104 only); the `sys0` entry for the target file; that the rest of the sector matches your verified dump; that the slot holds a plugin; and that `PATCH.BIN` is a `CASIODICPLUGIN10` image (also `hdr+0x22 == 0`, code base `0x70000000`) that fits.
- It saves the original sector to `PATCHLOG.BIN` on the card and reads it back **before** erasing.
- **Two builds per target:** `dryrun/` never writes flash. `write/` waits until you **hold 訳/決定 for 3 s**, then erases and programs the sector (about 5 s) and verifies it. On a mismatch it retries once, then writes the original back.
- PC harness (simulated chip): patch, restore to a byte-identical dump, retry after a failed program, fallback restore, and refusals for an oversized, non-plugin or missing PATCH.BIN, a modified sector and a used placeholder. In every case only the target sector was erased.

## Installing SDLOAD into cj136m (XD-A4800 only)

**Step 1: dry run.** Card (FAT32, ≤32 GB) root holds only:
- `UPDADN2.BIN` + `UPDADN3.BIN` from `sdcard/cj136m/dryrun/`
- `PATCH.BIN` = a copy of `sdcard/plugins/SDLOAD.BIN`
- `PATCHLOG.BIN` from `python3 tools/make_patchlog.py "/Volumes/NO NAME/PATCHLOG.BIN"`

Test Menu → `8 OS UPDATE`. Expect `DRY RUN OK: all checks passed`. Then check the backup:
`python3 tools/read_patchlog.py "/Volumes/NO NAME/PATCHLOG.BIN" --nor ../XD-A4800/NOR/C104_NOR.BIN` → "Backup MATCHES".

**Step 2: write.** Swap in the files from `sdcard/cj136m/write/` and make a fresh `PATCHLOG.BIN`. Run OS UPDATE and hold 訳/決定 when asked. Expect `PATCHED and verified.` Keep the `PATCHLOG.BIN` from every run (ours are in `logs/`).

**Step 3: run.** Copy the contents of `../homebrew/hbl/sdcard/` to the card root (the Homebrew Launcher + the `HOMEBREW/` programs) and open 類語例解辞典 ([F] in メニュー 国語系). The launcher lists `\\crd0\HOMEBREW\*.BIN`; cursor up/down to choose, 訳/決定 to run. See `../homebrew/hbl/README.md` and `../homebrew/sdload/README.md`.

**Undo** (any target): `python3 tools/make_restore.py ../XD-A4800/NOR/C104_NOR.BIN "/Volumes/NO NAME/PATCH.BIN" --target <target>`, make a fresh `PATCHLOG.BIN`, and run that target's write build. That puts the byte-exact original plugin back.

Earlier tests (the HL412 add-in, the BARE/PROBE2 plugins, the v1.0 dap412-only builds) are in `../_archive/NOR_Patch/`.

If the unit ever freezes in the middle of a write, remove the batteries for a minute and boot it. The BIOS and OS are untouched, so it boots, and you can run the restore from the Test Menu.

## Build

`cp Makefile.dist Makefile && make` (needs `gcc-sh-elf`). The SDLOAD plugin and SDBOOT programs: see `../homebrew/sdload/README.md`. `make test [TGT=cap026] [DRYRUN=1]` builds the PC harness:
`tests/harness C104_NOR.BIN card.img PATCH.BIN PATCHLOG.BIN out_nor.bin` (`DRYRUN=1 make test` for the dry-run build; `SIM_FAIL_PROGRAM=n,m` injects program failures).
