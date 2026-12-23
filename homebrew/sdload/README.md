# SDLOAD + homebrew tools (XD-A4800, cj136m slot = 類語例解辞典)

This folder has the **SDLOAD** plugin (packaged as the SDLDR add-in, or flashed into the cj136m slot by `../../NOR_Patch/`) and the homebrew programs that
run on top of it. Build toolchain for everything here (Ubuntu: `apt install gcc-sh-elf binutils-sh-elf`):

    F="-mb -m4a-nofpu -mrenesas -O2 -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -Wno-unused-function"

## SDLOAD (the plugin)
Flashed into the cj136m slot with NOR_Patch. When you open 類語例解辞典 it:
1. opens `\\crd0\SDBOOT.BIN` with the OS's own file calls (syscalls 0x37 open, 0x3a size, 0x3c read, 0x38 close,
   through the dispatcher at [0x74000000] = 0x803073C8, table 0x80376B2C; numbers as in brijohn/libdataplus),
2. copies it into the plugin RAM window at 0x74000800 (max 0x7800 bytes = 30 KB),
3. flushes the caches and calls `int entry(u32 *os_arg, u32 syscall_dispatcher)` at 0x74000810,
4. returns the program's value to the OS (-2 = clean exit back to the menu).

With the Homebrew Launcher (`../hbl/`) on the card as `SDBOOT.BIN`, opening 類語例解辞典 gives you the program list;
to run a single program instead, copy it to the card as `SDBOOT.BIN` directly.

    sh-elf-gcc $F -c start.S sys.S sdload.c && sh-elf-gcc $F -T plugin.ld start.o sdload.o sys.o -lgcc -o sdload.elf
    sh-elf-objcopy -O binary -j .header -j .text sdload.elf ../../NOR_Patch/sdcard/plugins/SDLOAD.BIN

For the SDLDR add-in, compile `sdload.c` with `-DSLOT_LABEL='"add-in"'` added and write the output to
`../SDLDR/sdldr.d01` instead.

**SDBOOT.BIN format:** 16-byte header `EXWSDBOOT1` + 6 zero bytes, code linked at 0x74000810 (see `sdboot.ld`), no
.bss, `int entry(u32 *os_arg, u32 dispatcher)`, return -2 for a clean exit. File syscalls used by the tools
(libdataplus numbers): 0x34 create, 0x35 delete, 0x3d write, 0x3f/0x40/0x41 findfirst/next/close.

## WHOAMI — show owner name + password (read-only)
Shows the current owner name and the 4-digit owner-name password, read from the live owner record in RAM (name at
+0x4C, password at +0x67). Each shows `(none set)` when blank. The record address is per firmware: XD-A4800 (CY104)
0x8C0F8F2C, XD-N4800 (CY468) 0x8C1535F4. WHOAMI checks which firmware it is on and says so if it doesn't know it; add
new models to the `fw[]` table in `whoami.c`. Writes nothing. Useful for a second-hand unit whose previous owner's
password is unknown. See `../../XD-A4800/NOR_findings/owner_name.md`.

    sh-elf-gcc $F -c whoami.c && sh-elf-gcc $F -T sdboot.ld whoami.o -lgcc -o whoami.elf
    sh-elf-objcopy -O binary whoami.elf WHOAMI.BIN

## NAMESET — set the owner name (no keyboard)
Runs on the XD-A4800 (CY104) and XD-N4800 (CY468). Reads the new name from `\\crd0\OWNER.TXT` (first line, up to 26
chars), backs up `sysram.dat` and `\\drv0\data\funcset.dat` to `\\crd0\SYSRAM.BAK` / `FUNCSET.BAK`, writes the name into
the owner record (the RAM copy of `funcset.dat`) and the settings block (0x8C000024), marks the name as registered (so it
also works on a unit with no name set), then saves both files with the OS's own routines. Per-model addresses and the
firmware check are in `ossave.h`:

| | XD-A4800 (CY104) | XD-N4800 (CY468) |
|---|---|---|
| Owner record in RAM, size | `0x8C0F8F2C`, 0xBC | `0x8C1535F4`, 0xE0 |
| Save routine for `funcset.dat` | `0x802C52AA` | `0x802F3226` |
| Save thunk for `sysram.dat` (file service #19) | `0x80350E68` | `0x8037A504` |
| "OK to save" thunk | `0x80350EA4` | `0x8037A534` |

v2 and v3 never saved `funcset.dat`, so their name reverted after a battery swap. Because it writes raw bytes it bypasses
the 4-digit menu password and allows **spaces and lowercase**, which the built-in editor refuses. The password and the
title (Mr./Ms.) are not touched.

    sh-elf-gcc $F -c nameset.c sys.S && sh-elf-gcc $F -T sdboot.ld nameset.o sys.o -lgcc -o nameset.elf
    sh-elf-objcopy -O binary nameset.elf NAMESET.BIN

## RSTNAME — restore the owner name
Puts the old name (or "no name") from `\\crd0\FUNCSET.BAK` (or `SYSRAM.BAK`) back into both RAM copies and saves both
files with the same OS calls as NAMESET. Safety net for NAMESET. The backup names are the same on every unit, so use a
separate card per unit, or move the `.BAK` files off the card first.

`ossave.h` checks the OS code and constants first, and both tools refuse on any other firmware. v4 was confirmed on the
XD-A4800 (name survives a battery swap, 2026-12-21). v5 adds the XD-N4800; it passes in an emulator against both NOR
dumps but hasn't been run on hardware yet.

    sh-elf-gcc $F -c rstname.c sys.S && sh-elf-gcc $F -T sdboot.ld rstname.o sys.o -lgcc -o rstname.elf
    sh-elf-objcopy -O binary rstname.elf RSTNAME.BIN

## demos/
DEMO (graphics), SNAKE and KEYVIEW live in `demos/` with their own build. Copy the built `.BIN`s into
`../hbl/sdcard/HOMEBREW/`.

Earlier one-off tools (the dictionary-name mappers, the \\data0 / \\drv0 write probes, the sysram/RAM dumpers, the
superseded SETNAME) are in `../../_archive/NOR_Patch/sdload/`. The decoded dictionary table is
`../../XD-A4800/Dictionary_Map/DICTIONARY_MAP.md`.
