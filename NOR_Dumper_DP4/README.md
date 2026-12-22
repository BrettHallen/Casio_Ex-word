# NOR SD Dump for DATAPLUS 4: back up an L-series EX-word's NOR from the Test Menu

`NOR_Dumper_DP4/` is the DATAPLUS 4 port of [`NOR_Dumper/`](../NOR_Dumper). It makes a full, verified copy of the
16 MB NOR flash onto an SD card, running as the Test Menu's SD-card "OS UPDATE" program. It is meant for the
**XD-SP4850 (L831)** and other L-series units (`CASIODICS03`, PVOS 5.00). Add-ins (dictscript NDUMP included) don't
launch on our XD-SP4850, which is why this route is needed.

**Status:** built and tested offline only (2026-12-21). Not run on hardware yet. The PC harness dumps both DATAPLUS 4
reference images (dictdump L823 XD-SP9500 and L850 XD-SF6200) bit-exact, through the same BIOS routine search the unit
will run, and changes no SD sector outside the placeholder.

**Safety:** the NOR is only ever read. The payload contains no flash command sequences. On the SD card it writes only
into a placeholder file you create beforehand, and without that file it only reports what it found.

## What you need

- An SD card of **2 GB or less** (the DP4 BIOS only handles standard-capacity cards). Use microSD with an adapter
  if the slot is microSD.
- Format it **FAT16**. On a Mac: Disk Utility → Erase → *MS-DOS (FAT)*, *Master Boot Record*. For a 2 GB card,
  macOS picks FAT16 by itself.
- Python 3 on the PC.

## Steps (XD-SP4850)

**Run 1: check only (nothing is written).**

1. Copy `sdcard/UPDADN2.BIN` to the root of the card. Put nothing else on it. DP4 only looks for `UPDADN2.BIN`, and
   the DP5 `UPDADN2/3.BIN` files are refused because of their header.
2. **Open the Test Menu.** With the unit off and the card in, hold **戻る/リスト** + **▲▲ページ送り**, then hold
   **電源** for about 5 s. At the MODEL popup, press **▶ ▶ 訳/決定**.
3. **Photograph the Test Menu**, then choose only the SD-card **OS UPDATE** item. Nothing else.
4. The payload should clear the screen and list the BIOS routines it found, then:
   - `BIOS CRC32 0-F000: ...` (a new value is expected: no L831 image exists)
   - `all SD/FAT routines found`
   - `R header: CASIODICS03R L831 size 0x01000000`
   - `No NORDUMP.BIN on the card. Check finished; nothing written.`

   Photograph the screen and press RESET.

**Run 2: the dump.** Only after run 1 showed `all SD/FAT routines found` and the L831 R header:

5. Create the placeholder (16 MB + 8 KB of tagged sectors), then eject the card properly:
   ```sh
   python3 tools/make_placeholder.py "/Volumes/NO NAME/NORDUMP.BIN"
   ```
6. Test Menu → OS UPDATE again. The screen should now also show `FAT: NORDUMP.BIN cluster … (tag OK)`, then a countdown.
   Hold **訳/決定** to start straight away, or wait. Press RESET to cancel.
7. Wait for `DONE`. 16 MB takes about a minute. Photograph the screen, which shows the CRC32, then press RESET.
8. Split and verify on the Mac:
   ```sh
   python3 tools/split_dump.py "/Volumes/NO NAME/NORDUMP.BIN" --out-dir ~/Desktop/SP4850
   ```
   This writes `L831_NOR.BIN` and `NORLOG.TXT`. The CRC32 must match the screen, and it must report "CRC in log
   MATCHES". Put the SHA-256 in `XD-SP4850/NOR/SHA256SUMS.txt`, and keep the `.BIN` out of git.

If the screen stays blank or frozen: wait two minutes, press RESET, and look at the card. A finished run leaves its
log at the end of `NORDUMP.BIN` (`split_dump.py` reads it) even if the screen code doesn't work on this unit.

## How it differs from the DP5 dumper

| | DP5 `NOR_Dumper` | DP4 `NOR_Dumper_DP4` |
|---|---|---|
| Header / file | `CASIO CY10x…`, `UPDADNZ…1.BIN` | `CASIO LY80x ADDIN MODULE FOR RELEASE ROM`, `UPDADN2.BIN` |
| Load / entry | `0x8c18ff80` / `0x8c190000` | `0x8809ff80` / `0x880a0000` (same as Casio's own DP4 updater) |
| BIOS / R header | `0x0–0x1FFFF`, `0x1FF80` | `0x0–0xFFFF`, `0xFF80` |
| NOR | 32 MB | 16 MB |
| SD | SDHI1 `0xa4cf0000`, SDHC | SDHI `0xa4550000`, byte addressing: ≤2 GB, FAT16 |
| Screen | own driver, colour LCDC at `0xb4000000` | the BIOS's own text routines (1 bpp frame buffer at `0x8800534c`, copied to the two panel controllers at `0xb4008000`/`0xb5008000`) |
| Keys | KEYSC | the BIOS's own 訳/決定 check |

BIOS routines, found by 32-byte masked signatures (`updadn/bios_sigs_dp4.h`, from `tools/gensigs_dp4.py`), shown
at their L823 addresses. On L850 the SD/FAT ones sit +0x144 higher; the screen and key ones are at the same addresses.

| Routine | L823 | Notes |
|---|---|---|
| SD + FAT init | `0x80009c2c` | |
| open | `0x80009c3a(path, 0)` | checks card detect (SD_INFO1 bit 5), then mount + FAT open; returns -1 on failure |
| mount / FAT open | `0x80007cfe(0)` / `0x80006600(path, 4, 0x80)` | cross-checked: must be the ones `open` calls |
| read / close | `0x80009ca6` / `0x80009c78` | |
| raw sector read / write | `0x80008f2c` / `0x8000909e` `(lba, count, buf)` | CMD17/18, CMD24/25 |
| clear / text / refresh | `0x80003ea6` / `0x80003f68(x, y, str)` / `0x80003a82` | the routines the BIOS's own SD-update screen uses |
| 訳/決定 held? | `0x80004210` | |

The SD/FAT routines are required: if any is missing or ambiguous, the payload stops before touching the card. The
screen and key routines are optional. Without them it runs blind and starts after the countdown.

## Building

```sh
sudo apt install gcc-sh-elf binutils-sh-elf     # Ubuntu 24.04 (gcc 13.2)
cp Makefile.dist Makefile
make            # -> sdcard/UPDADN2.BIN
make test       # PC harness: ./tests/harness <nor-image> <fat16-card-image> <copy-of-NORDUMP.BIN>
make sigs L823=<L823 NOR> L850=<L850 NOR>   # regenerate bios_sigs_dp4.h (checks uniqueness on both)
```

## Files

| Path | What |
|---|---|
| `sdcard/UPDADN2.BIN` | Ready-to-use payload (v0.1) |
| `updadn/nor_sd_dump_dp4.c` | Payload source |
| `updadn/start.S`, `updadn/link.ld` | 128-byte LY80x header, start-up, linker script (entry `0x880a0000`) |
| `updadn/bios_sigs_dp4.h` | DP4 BIOS routine signatures |
| `tools/make_placeholder.py` | Creates the tagged `NORDUMP.BIN` (16 MB default) |
| `tools/split_dump.py` | Splits the result into `<model>_NOR.BIN` + `NORLOG.TXT`, checks the CRC |
| `tools/gensigs_dp4.py` | Regenerates the signatures |
| `tests/` | PC test harness |

## Risks

- **Choose only OS UPDATE in the Test Menu.** Other items (format, data-in, reset) can erase the unit.
- Put only `UPDADN2.BIN` and `NORDUMP.BIN` on the card. Never Casio firmware files (`LY*OS*.BIN`, `LY*D0*.BIN`).
- Worst plausible failure: a hang (press RESET) or a damaged SD card. The NOR is never written.
- Untested assumption: that the Test Menu leaves the panel controllers in a state the BIOS text routines can draw on.
  If not, the screen stays unchanged but the dump and log still work.
