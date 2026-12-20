# NOR SD Dump: back up an EX-word's NOR flash from the Test Menu

`NOR_Dumper/` makes a full, verified copy of the NOR flash of a Casio EX-word onto an SD card. It was proven on the **XD-A4800** (DATAPLUS 5, CY104), and from v3.0 it is meant for DP5, DP6 and XD-D units too (see [Other models](#other-models)). It needs no PC connection and no add-in. It runs as an "OS UPDATE" program from the hidden Test Menu.

**Status:** working. On 2026-12-19 it dumped the XD-A4800 (`C104`, 32 MB, CRC32 `B051B0A4`). The image's hash is in [`../XD-A4800/NOR/SHA256SUMS.txt`](../XD-A4800/NOR/SHA256SUMS.txt).

**Safety:** the NOR is only ever read. On the SD card it writes only into a placeholder file you create beforehand.

## Quick start (XD-A4800)

You need a spare SD card of 32 GB or less, and Python 3 on the PC.

1. **Format the card** as FAT32. On a Mac: Disk Utility → Erase → *MS-DOS (FAT)*, *Master Boot Record*. A fresh card keeps the placeholder in one piece.
2. **Copy the payload**: `sdcard/UPDADN2.BIN` and `sdcard/UPDADN3.BIN` → root of the card. They are the same program with two header spellings, and the loader runs whichever one its firmware accepts.
3. **Create the placeholder** (32 MB + 8 KB of tagged sectors):
   ```sh
   python3 tools/make_placeholder.py "/Volumes/NO NAME/NORDUMP.BIN"
   ```
   Then eject the card properly.
4. **Open the Test Menu.** With the unit off and the card in, hold **戻る/リスト** (right-hand key cluster) and **▲▲ページ送り** (left side, *not* the cursor ▲). Then hold **電源** for about 5 s. At the MODEL popup, press **▶ ▶ 訳/決定**.
5. **Choose `8 OS UPDATE`**, and nothing else. The payload starts by itself.
6. **Check the screen.** It should show:
   - the BIOS CRC32 (`B4E2DDED` on the XD-A4800) and "all routines found", with eight addresses
   - the R header (`CASIODICS04R C104 size 0x02000000`)
   - `FAT: NORDUMP.BIN cluster … (tag OK)`

   Then a 15 s countdown starts. Hold 訳/決定 to start straight away, or press RESET to cancel.
7. **Wait for `DONE`.** Writing 32 MB takes about a minute and a half, with progress on the bottom line. Photograph the screen, which shows the CRC32. Then press RESET.
8. **Split and verify on the PC:**
   ```sh
   python3 tools/split_dump.py "/Volumes/NO NAME/NORDUMP.BIN" --out-dir ~/Desktop/A4800
   ```
   This writes `C104_NOR.BIN` and `NORLOG.TXT`. The CRC32 it prints must match the screen, and it reports "CRC in log MATCHES".

To dump again, run `make_placeholder.py` again. A used file is refused on purpose.

If the payload stops with a red message, nothing has been written unless it says otherwise. Photograph the screen; the message says what went wrong.

## How it works

The Test Menu's SD-card OS UPDATE looks for `UPDADNZ.BIN` down to `UPDADN1.BIN` on the card. It checks for a 128-byte header starting `CASIO CY10x ADDIN MODULE FOR RELEASE ROM`, copies the file to `0x8c18ff80` and jumps to `0x8c190000`. The loader itself writes no flash; Casio's real updater does that after it starts. Our file replaces that updater entirely.

Once running, the payload can't use OS services: the add-in window at `0x74000000` isn't mapped, and touching it resets the unit. Instead it calls the **BIOS's own SD-card and FAT code**. The routines were found by disassembling the XD-A10000 (CY102) image from dictdump; its BIOS is byte-identical to the XD-A4800's (CRC32 `B4E2DDED`). On other BIOS builds the same routines sit at shifted addresses, so v3.0 locates them by signature. CY102 addresses:

| Routine | Address | Notes |
|---|---|---|
| SD + FAT init | `0x8000c3a0` | powers the SDHI1 controller (`0xa4cf0000`) |
| open (read-only) | `0x8000c3f0` | refuses with -37 on the A4800, see below |
| mount | `0x8000b114(0)` | returns 1 on success, identifies the card (SD/SDHC) |
| FAT open | `0x8000999c(path, 4, 0x80)` | |
| read / close | `0x8000c476` / `0x8000c442` | |
| raw sector read | `0x8000c6a0(lba, count, buf)` | CMD17/18 |
| raw sector write | `0x8000c834(lba, count, buf)` | CMD24/25; present but never called by the BIOS itself |

The BIOS FAT code can't create files. So the payload overwrites the sectors of a **placeholder file**:

1. **Find the BIOS routines.** It searches the BIOS for each routine by signature. If any one is missing or ambiguous, it stops before calling anything.
2. **Read the flash size and model** from the R header at `0x8001FF80`.
3. **Initialise the SD card and open `NORDUMP.BIN`.** On the A4800 the controller's card-detect bit (SD_INFO1 bit 5) never sets; SD_INFO1 reads `0x0780`, where the DAT3 bit says a card is present. So when the BIOS open returns -37, the payload skips that one check and mounts and opens the file directly.
4. **Get the nonce.** It reads the file's first sector, which holds the placeholder's random 8-byte nonce.
5. **Find the file on the card.** It reads the FAT boot sector and root directory itself to get the file's first sector. If that fails, it searches the raw sectors instead.
6. **Copy the NOR**, 16 sectors at a time. Before each chunk, every sector's tag is checked: `EXWNORDUMP-SLOT1`, the nonce, the right index and the right total. After writing, the chunk is read back and compared. Fragmented files are followed.
7. **Finish.** It writes its log into the last 16 sectors and prints the CRC32 of the image next to a fresh re-read of the flash.

The FAT and directory entries are never written, so the file keeps its name and size.

## Building

```sh
sudo apt install gcc-sh-elf binutils-sh-elf     # Ubuntu 24.04 (gcc 13.2); on a Mac, use an Ubuntu container
cp Makefile.dist Makefile
make            # -> sdcard/UPDADN2.BIN and UPDADN3.BIN
make test       # builds tests/harness (PC test harness)
```

`synco` is emitted as `.word 0x00ab` because the code is compiled for `-m3`. The PC harness compiles the same C file against simulated BIOS calls. For example, with a FAT32 image made by `mkfs.vfat` and `mcopy`, it shows that the output is bit-exact and that no sector outside the placeholder changes:

```sh
./tests/harness <nor-image> <card-image> <copy-of-NORDUMP.BIN>
```

## Files

| Path | What |
|---|---|
| `sdcard/UPDADN2.BIN`, `sdcard/UPDADN3.BIN` | Ready-to-use payload (v3.0), `CY10x` and `CY10x2` headers |
| `updadn/nor_sd_dump.c` | Payload source |
| `updadn/start.S`, `updadn/link.ld` | 128-byte header, start-up code, linker script (entry `0x8c190000`) |
| `updadn/bios_sigs.h` | BIOS routine signatures (generated by `tools/gensigs.py` from the CY102 NOR) |
| `updadn/font8x12.h` | 8×12 font from brijohn/libdataplus |
| `tools/make_placeholder.py` | Creates the tagged `NORDUMP.BIN` |
| `tools/gensigs.py` | Regenerates `bios_sigs.h` |
| `tools/split_dump.py` | Splits the result into `<model>_NOR.BIN` and `NORLOG.TXT`, and checks the CRC |
| `tests/` | PC test harness |
| `archive/addin_attempt/` | The earlier add-in dumpers (NDIAG, stock NDUMP, HELLO). They never launched on any of our units; kept for reference |

## Other models

v3.0 doesn't hard-code addresses. It finds the eight BIOS routines in the unit's own BIOS by 32-byte masked signatures taken from the CY102 BIOS (`updadn/bios_sigs.h`, generated by `tools/gensigs.py`). It refuses to touch the card unless every routine matches exactly once.

These dictdump NOR images were checked offline. Every routine was found exactly once, and the PC harness then dumped each image bit-exact:

| BIOS | Units | CRC32 0-1F000 | Routines at |
|---|---|---|---|
| DP5 2009/12/21 | CY102, CY113, CY126, **CY104 (our XD-A4800)** | `B4E2DDED` | open `8000C3F0`, sd_write `8000C834` |
| DP6 2010/12/01 | CY167 (XD-B9800), CY197 | `26557F51`, `200B89E0` | shifted by +0x3C |
| XD-D 2011/11 | CY405 (XD-D10000), CY413 | `96D4A4E4`, `0603CC81` | shifted by +0x6C |

All of these firmwares contain the same Test Menu loader: it looks for `UPDADN?.BIN`, loads it at `0x8c18ff80` and enters at `0x8c190000`. The header string varies. CY167 expects `CASIO CY10x2ADDIN…`, the others `CASIO CY10x ADDIN…`. The loader tries `UPDADNZ` down to `UPDADN1`, skipping files whose header doesn't match, so putting both `UPDADN3.BIN` (CY10x2) and `UPDADN2.BIN` (CY10x) on the card covers both.

Our XD-B6800 (CY163, BIOS 2010/12/15) and XD-D4850 (CY425, BIOS 2012/05/17) have newer BIOS builds than any reference image. That's what the signature search is for: run the payload without a `NORDUMP.BIN` first, and it lists what it found and stops before writing anything. The DATAPLUS 4 units (L-series, `CASIO LY80x` header, 16 MB NOR, different SD hardware) need a separate payload. The DP7 XD-N4800 is untested.

## Risks

- **Choose only `8 OS UPDATE` in the Test Menu.** Other items, such as format, data-in or reset, can erase the unit.
- Put only `UPDADN2.BIN`, `UPDADN3.BIN` and `NORDUMP.BIN` on the card. Never Casio firmware files (`CY*OS*.BIN`, `CY*D0*.BIN`).
- Use a spare card. The worst plausible failure is a hang (press RESET) or a damaged SD card. The NOR is never written: the payload contains no flash command sequences.

## Credits

dictscript (original NOR dumper idea), brijohn (libdataplus, elf2d01, buildscripts), brain-hackers (exword-template), TheRainbowPhoenix (UPDADN header layout), dictdump (CY102 NOR image used for the reverse engineering).
