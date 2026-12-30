# XD-SP4850 (DATAPLUS 4) workup: NOR dump and first steps

Status: **dumped. `NOR/L831_NOR.BIN` is a full 16 MB image (`CASIODICS03RL831`); add-ins run on this unit. Use [`homebrew/ndump_dp4`](../homebrew/ndump_dp4) to dump it again. The plans below are kept for reference** (2026-12-31). This follows `REPRODUCTION_GUIDE.md`, and calls out where the
DATAPLUS 4 generation differs from the DP5 XD-A4800 (CY104) that the guide was written on.

## From the unit (Brett, 2026-12-21)

```
MODEL:      L831
OS Ver.:    02.00 2008/07/04 17:19
APL Ver.:   02.00 2008/07/24 18:48
DATA1 Ver.: 01.00 2008/07/22 15:27

ROM checksum:    0xB88F
NAND 1 checksum: 0x809C

From exword output:
Model: gy131,ON,0200
Sub: gy831
Capabilities: SW P 
Capacity: 52428800
```

This confirms the model code **L831** and that libexword talks to the unit. The 50 MB internal capacity has room for the 16 MB dump.

## The unit

| | XD-SP4850 |
|---|---|
| Generation | DATAPLUS 4, Casio "L-series" firmware (`CASIODICS03`, PVOS 5.00) |
| Extended model / sub-model | **L831** (confirmed on the unit) / gy831, product ID 191 (dictscript `docs/model-and-addon-list.md`) |
| Family | XD-SP (2008). XD-SP4800 = L821; XD-SP4850 is the later variant |
| Display | 5-inch main LCD, 480×320, **monochrome**, backlit, touch; plus a 2.6-inch handwriting pad (from the XD-SP4800/6600 launch article) |
| Expected NOR | 16 MB, R header `CASIODICS03RL831` at NOR `0xFF80` (inferred from the L823 and L850 reference images) |

To confirm on the unit: BIOS and OS dates on the Model popup, and the card slot type. The BIOS only addresses cards in
byte mode (standard SD), so use a **2 GB or smaller** card, formatted FAT16.

## Reference images (dictdump)

github.com/dictdump/dictdump has two DATAPLUS 4 NOR images. No L831 image exists, so these are the closest:

| Image | Unit | Year | SHA-256 (first 16) | BIOS CRC32 0-0xF000 |
|---|---|---|---|---|
| `L823_NOR…BIN` | XD-SP9500 (L823), **same XD-SP family** | 2008 | `4ff21bf03e3b0914` | `C135A69C` |
| `L850_NOR…BIN` | XD-SF6200 (L850) | 2009 | `ee63bc47e4ed88a8` | `8754F007` |

The dictdump folder `nor-and-nand-updater/L-series-dataplus4-updater/UPDADN2.BIN` is **mislabelled**: its header reads
`CASIO CY10x`, so it is a DP5 module and a DP4 loader will skip it. The genuine DP4 updater sits inside the NOR as
`sys0` file `UPDADN2.BIN` (L823: NOR `0xB2DA30`, 0x43AF0 bytes).

## How DATAPLUS 4 differs from the DP5 playbook

| Item | DP5 XD-A4800 (CY104) | DP4 (L823/L850, so expected on L831) | Impact |
|---|---|---|---|
| CPU core | SH-4A, big-endian | **SH-3 class**, big-endian (BIOS sets the SH-3 MMUCR/CCR at `0xFFFFFFE0`/`0xFFFFFFEC`) | Build with `-m3 -mb` (our payloads already do). No `ocbwb`/`icbi`/`synco`, and cache flushing goes through the SH-3 CCR |
| RAM | `0x8C000000` | **`0x88000000`** (genuine updater loads at `0x8809FF80`, entry `0x880A0000`) | New link address for any UPDADN payload |
| NOR | 32 MB, 128 KB sectors | **16 MB**, R header flash size `0x01000000`, block field `0x20000` | Dumper size; re-probe the chip before any write |
| BIOS | `0x0–0x1FFFF`, R header at `0x1FF80` | **`0x0–0xFFFF`**, R header at **`0xFF80`** | Header and CRC guard offsets change |
| R/B/A headers | `CASIODICS04` | `CASIODICS03`; B at `0x20000`, OS A at `0x220000` (L823) / `0x230000` (L850), A(L100) near `0x420000` | Region map re-derived per unit |
| SD controller | SDHI1 at `0xA4CF0000`, SDHC capable | Different block at **`0xA4550000`** (SDHI-like registers, data at `+0x30`); BIOS uses byte addressing = **≤2 GB SD only** | New BIOS signatures; small card |
| BIOS SD routines (L823) | found by `bios_sigs.h` | `sd_read(lba,n,buf)` `0x80008F2C` (CMD17/18), `sd_write` `0x8000909E` (CMD24/25), `sd_cmd` `0x800093E4`, card init `0x80009584` via `0x80009E60`, block layer `0x8000A5DC`. **L850 has the same code shifted +0x144** | Signature approach carries over; signatures need regenerating from L823 + L850 |
| Test Menu OS UPDATE | tries `UPDADNZ…1.BIN`, header `CASIO CY10x…` | Looks for **`\\crd0\UPDADN2.BIN` only**, header **`CASIO LY80x ADDIN MODULE FOR RELEASE ROM`**. Same file layout: load address at `+0x30`, entry at `+0x34` (OS check routine L823 `0x80053402`) | DP4 needs its own UPDADN build; DP5 `UPDADN2/3.BIN` will be refused |
| Add-in descriptors | `infodp5.htm`/`infogt5.htm` | `infodp3/4/4x.htm`, `infogt3/4/4x.htm` (no dp5) | Use DP3/DP4 descriptor names |
| Content-code table | `0x36BB10`, no `0x700` | L823 `0x354E3C` (45 entries), L850 `0x38DDA0` (50 entries); also **no `0x700`** | Same open question as DP5: whether `dicapl="700"` add-ins launch |
| Plugin format | `CASIODICPLUGIN10`, load `0x74000000` | Same (67 of 68 built-ins load at `0x74000000`) | Plugin ABI probably carries over; verify syscall table |

## Plan for the XD-SP4850

### Route A (try first): stock dictscript NDUMP add-in, no Test Menu needed

dictscript's NDUMP checks for the R header at `0x8000FF80` first. That is exactly where DP4 keeps it, and the DP4
firmware reads the `infodp3.htm`/`infogt3.htm` descriptors that dictscript ships. Both dictdump DP4 images are named
`L8xx_NOR…`, which is NDUMP's output naming. So NDUMP may well run on DP4 even though it never launched on our DP5/DP6
units. It only reads NOR and writes one file.

Ready-built: `XD-SP4850/addin/NDUMP/` (stock `ndump.d01`, SHA-256 `9b5cc067…`, with CRLF `infodp3.htm`/`infogt3.htm`).

```
cd ~/Documents/GitHub/Casio_Ex-word/XD-SP4850/addin
exword
connect
model                    # note the model strings
dict list                # check what is installed first
dict auth brett          # or "dict reset brett" the first time (WIPES installed add-ins)
dict install NDUMP
exit
```

On the unit: Library → 本体保存 → **NOR Dumper v1.2 (DP4)** → 訳/決定. It shows nothing; give it about 30 s (16 MB), then:

```
exword
connect
list                     # expect L831_NOR.BIN, 16777216 bytes
get L831_NOR.BIN
exit
shasum -a 256 L831_NOR.BIN
```

If it bounces straight back to the Library (読み込み中です), DP4 has the same add-in gate as our DP5/DP6 units. Go to route B.

**Retry this route (2026-12-31).** The bounce on 2026-12-21 was before the libexword fix of 2026-12-22 (`_crypt()` damaged the
`.htm` files of every add-in it installed), so it says nothing about whether add-ins run on DATAPLUS 4. In the L823 and L850
images the descriptor names, plugin header and system-call numbers all match what stock NDUMP uses, and its code is plain SH-3.
Run `dict remove NDUMP` before installing. Use the copy in this folder, not `homebrew/ndump` (v1.3): that one has DATAPLUS 5
descriptors and colour-screen SH-4A code, so it can't run here.

### Route B: DP4 port of NOR_Dumper via Test Menu OS UPDATE

Fallback if the route A retry still bounces.

Built: [`NOR_Dumper_DP4/`](../NOR_Dumper_DP4) (`UPDADN2.BIN` with the `CASIO LY80x` header, linked at `0x8809FF80`,
DP4 BIOS SD/FAT, screen and key routines found by signature). Tested offline: bit-exact dumps of the L823 and L850
reference images in the PC harness. Steps, card requirements (≤2 GB, FAT16) and the check-only first run are in its README.

### After the dump (same as the guide)

- Record SHA-256 in `XD-SP4850/NOR/SHA256SUMS.txt`; keep the `.BIN` out of git.
- Flash ID/CFI probe (`NOR_Probe`) needs the same DP4 port (header, link address, SH-3 cache handling) before it can run.
- Dictionary/label map: `modelcfg` and the `sys0` directory move; find them in the dump.
- Owner-name offsets, key map: re-measure.

## What Brett needs to do on the unit

1. ~~Model popup~~ and 2. ~~USB contact~~: done (see "From the unit").
3. **Route A again**, with the fixed libexword.
4. Route B if that bounces: follow `NOR_Dumper_DP4/README.md` (check-only run first, then the dump).

Nothing here writes NOR. `dict reset` wipes installed add-ins, so check the Library first.
