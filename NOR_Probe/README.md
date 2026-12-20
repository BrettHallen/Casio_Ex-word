# Flash ID probe: identify an EX-word's NOR flash chip (query only)

First step of the firmware-patch route (see `../XD-A4800/NOR_findings/firmware_patch_scoping.md`). It reads the NOR chip's manufacturer and device ID, its sector-protection bits and its CFI table (size, erase-block layout, write-buffer size), and puts them on screen and into `FLASHID.BIN` on the SD card.

**Safety:** it sends the chip only the standard query commands: `F0` (reset), `AA 55 90` (autoselect) and `98` (CFI). It never sends erase (`80`), program (`A0`, `25/29`) or lock commands, so nothing in the NOR can change. Like the NOR dumper, it writes only into a placeholder file on the SD card.

While the chip answers queries it can't serve code, so the query runs from RAM with interrupts and exceptions blocked, and it puts the chip back in read mode before anything else runs. Then it checks that the NOR reads back exactly as before (`read mode back: … same`, two equal CRCs).

## Run it (XD-A4800 first, or any spare DP5/DP6/XD-D unit)

1. On a FAT32 card (32 GB or smaller), copy `sdcard/UPDADN2.BIN` and `sdcard/UPDADN3.BIN` to the root. **Remove any other `UPDADN*.BIN`** (such as the NOR dumper's): the loader runs the highest-numbered one it accepts.
2. Create the log placeholder:
   ```sh
   python3 tools/make_flashid.py "/Volumes/NO NAME/FLASHID.BIN"
   ```
   Eject the card properly.
3. Open the Test Menu as for the NOR dump: unit off, hold **戻る/リスト** + **▲▲ページ送り**, hold **電源** about 5 s, then **▶ ▶ 訳/決定** at the MODEL popup. Choose **`8 OS UPDATE`**.
4. It runs straight away, with no countdown, and takes about a second. **Photograph the screen**, then press RESET.
5. On the PC:
   ```sh
   python3 tools/read_flashid.py "/Volumes/NO NAME/FLASHID.BIN"
   ```
   This prints the log and saves `FLASHID.TXT`. Send me the log or the photo.

If the screen freezes partway through, remove the batteries for a minute. That also resets the flash chip to normal read mode.

## What we expect (CY104)

The OS driver suggests a Spansion-style chip (S29GL family). The R header already gives a 128 KB block size, so we expect `CFI OK: size 32 MB, write buffer 32 bytes`, with uniform 128 KB sectors and every protect bit `00`. Any difference changes how the patcher must erase and write.

## Build

`cp Makefile.dist Makefile && make` (needs `gcc-sh-elf`). `make test` builds a PC harness that runs the whole program against a NOR image and a FAT card image with simulated flash answers:
```sh
tests/harness C104_NOR.BIN card.img FLASHID.BIN
```
The SD/FAT/BIOS code is the proven NOR SD Dump v3.0 code, unchanged.
