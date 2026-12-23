# EXPLR: file explorer for the Homebrew Launcher (XD-A4800)

EXPLR browses the EX-word's volumes and shows what's inside files. It runs from the Homebrew Launcher
(`../hbl/`, SDLOAD in the cj136m slot = 類語例解辞典), like DEMO, SNAKE and the name tools.

## Where it comes from

"EXPLR" is the app id of **EXWord Explorer** (github.com/TheRainbowPhoenix/EXWord-Explorer), a community add-in
built on the gint-exword kernel and packaged as a dictionary add-in (`explorer.d01`, `dicapl` add-in route). On
our XD-A4800 that route bounces like every other homebrew add-in (no plugin-table entry for its code, see
`../../XD-A4800/NOR_findings/addin_loader_RE.md`). A straight port isn't practical: it needs the gint runtime,
which takes over the hardware and is much bigger than the launcher's 30 KB window, and the upstream repo has no
licence file. So this is a **fresh program written for our SDBOOT ABI** that does the useful part of the job.
No code was copied from EXWord Explorer.

| | EXWord Explorer (add-in) | EXPLR (this folder) |
|---|---|---|
| Runs via | dictionary add-in (bounces on XD-A4800) | Homebrew Launcher / SDBOOT |
| Size | gint program | 8.8 KB (`EXPLR.BIN`), 9.9 KB (`EXPLRCP.BIN`) |
| Browse volumes and folders | yes | yes: `\\drv0`, `\\data0`, `\\data1`, `\\sys0`, `\\crd0` |
| Hex view | yes | yes |
| Text view | no | yes (ASCII, Shift-JIS shows as `.`) |
| Picture preview | Casio bitmaps, CJF fonts | Casio `.gra` 1-bit pictures (e.g. `title.gra`) |
| Copy to card | copy/move/rename/delete | `EXPLRCP.BIN` only: copy one file to the card root |
| USB remote | yes | no |

## Two builds

- **`EXPLR.BIN`: read-only.** It only opens files for reading and lists folders. It can't write anything,
  anywhere: the create/write syscall stubs are never called (checked in the binary).
- **`EXPLRCP.BIN`: adds copy-to-card.** In a folder list, **Right** on a file asks "Copy to `\\crd0\NAME.EXT` ?"
  and copies it after 訳/決定. It writes only to the card root, uses an 8.3 upper-case name, never overwrites an
  existing file, and checks the size afterwards. Useful for pulling files out of `\\drv0` folders that USB can't
  enter (lowercase folders such as `sys_bak`). Both builds are in `../hbl/sdcard/HOMEBREW/`. **Not run on hardware yet.
  Nothing writes to internal memory or NOR.**

## Use

Copy `EXPLR.BIN` (and/or `EXPLRCP.BIN`) into `\HOMEBREW\` on the card, open 類語例解辞典, pick it in the launcher.

| Key | Folder list | Viewer |
|---|---|---|
| Up / Down | move (hold to repeat) | scroll a line (HEX) / page (TEXT) / 16 rows (PIC) |
| Page up / down | jump a screen | page (hold to go faster: x8, then x64) |
| 訳/決定 | open folder / view file | close the file |
| Right | open (EXPLRCP: copy file to card) | switch HEX → TEXT → PIC (PIC only for `.gra`) |
| Left | up one folder (on the volume list: jump to "Back to launcher") | close the file |

The status line shows the selected file's size and attr byte (hex), or the error code when a folder can't be listed.

**Card listings (v4, from HW photos 2026-12-21):** the OS reports the same attrs on the card as on `\\drv0`
(folder 5, file 1), so a folder is `attr & 0x14` everywhere. Many entries on a Mac-written card are 8.3 aliases of
Japanese/long names and contain Shift-JIS bytes: they're real folders, shown with `?` for the characters we have no
glyph for (no kanji font), sorted after the ASCII names, and marked "(Japanese name)" in the status line. EXPLR
still hides names with control bytes, deleted-looking names (first byte 0xE5) and repeats ("hid 0x.. bad").
(v3 wrongly assumed FAT attrs on the card, so every folder there showed as a file and opening it gave -14.)
"[ Back to launcher ]" returns -2, so the launcher list comes back. It also exits after 5 minutes idle.

On the XD-A4800 (CY104, checked by Brett 2026-12-21): `\\drv0`, `\\data0`, `\\data1` and `\\crd0` list through the OS.

## `\\sys0` (read straight from NOR)

The OS's folder search refuses `\\sys0`: findfirst returns **0x1C** (the same value MAPPER saw on 2026-12-20). EXWord
Explorer's notes say this firmware family needs a different native record for `sys0`, which add-in calls don't give.
So EXPLR (v2) reads sys0's own directory table from the NOR chip instead, read-only, through the uncached
0xA0000000 view:

- table at NOR **0x460BB0**, 32-byte entries, ends at a 0x00/0xFF byte (C104: 287 entries)
- `+0` name[16], `+16` u16 folder id (0xFFFF for files), `+18` u16 parent (0xFFFF = root, files: their folder id),
  `+20` u32 NOR offset of the data, `+24` u32 size, `+28` u32 attr (0x80000316 = folder)
- 14 root folders (`programs`, `drivers`, `resources`, `sys_bin`, `bmp`, `stem`, `iDECVol`, `font`, `HWR`, `txtvw`,
  `cj006`, `menu`, `bmp_com`, `bmp5`); `sys_bin` holds `modelcfg.bin` and the 93 built-in plugins (`.dca`)

Files there open in the same viewer (the status line also shows the NOR offset), and EXPLRCP can copy them to the
card. EXPLR checks the first entry is `programs` with the folder attr; on other firmware it says "\\sys0 table not
recognised" instead of guessing. Folder detection uses `attr & 0x14`
(`\\drv0` reports 5 for folders, 1 for files; FAT folders on the card report 0x10).

## Memory use

Code + data at 0x74000800 (must end below 0x74005000, checked by `build.sh`), list entries (160 x 40 bytes) at
0x74005000, read buffer (5 KB) at 0x74006A00, all inside the 0x74000000 window. No `.bss`, no statics written.
Stack use about 1.2 KB.

## Build

    ./build.sh            # needs gcc-sh-elf + binutils-sh-elf (Ubuntu apt); makes EXPLR.BIN and EXPLRCP.BIN

`lcd.h`, `colors.h`, `font8x12.h`, `sys.S`, `sysseek.S` and `sdboot.ld` are copies from `../sdload/`.

## PC preview

    tests/run.sh "DO]]UUUODDORRRLLL"          # keys: U D [ ] O L R ; COPY=1 for the copy build

Builds `explr.c` against `tests/host_explr.h` (fake LCD, scripted keys, OS file calls mapped onto a fake tree made
by `tests/mkmock.py`), with AddressSanitizer, and writes one frame per key wait to `tests/frames/*.ppm`.
`preview.png` is a contact sheet from it.
