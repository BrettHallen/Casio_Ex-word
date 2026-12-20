# SDLOAD + homebrew tools (XD-A4800, cj136m slot = 類語例解辞典)

This folder has the **SDLOAD** plugin (flashed into the cj136m slot by NOR_Patch) and the homebrew programs that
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
    sh-elf-objcopy -O binary -j .header -j .text sdload.elf ../sdcard/plugins/SDLOAD.BIN

**SDBOOT.BIN format:** 16-byte header `EXWSDBOOT1` + 6 zero bytes, code linked at 0x74000810 (see `sdboot.ld`), no
.bss, `int entry(u32 *os_arg, u32 dispatcher)`, return -2 for a clean exit. File syscalls used by the tools
(libdataplus numbers): 0x34 create, 0x35 delete, 0x3d write, 0x3f/0x40/0x41 findfirst/next/close.

## WHOAMI — show owner name + password (read-only)
Shows the current owner name and the 4-digit owner-name password, read from the live settings copy in RAM
(name @0x8C0F8F78, password @0x8C0F8F93). Writes nothing. Useful for a second-hand unit whose previous owner's
password is unknown. See `../../XD-A4800/NOR_findings/owner_name.md`.

    sh-elf-gcc $F -c whoami.c && sh-elf-gcc $F -T sdboot.ld whoami.o -lgcc -o whoami.elf
    sh-elf-objcopy -O binary whoami.elf WHOAMI.BIN

## NAMESET — set the owner name (no keyboard)
Reads the new name from `\\crd0\OWNER.TXT` (first line, up to 26 chars) and writes it into the live settings region
in RAM (0x8C000024) and the display copy (0x8C0F8F78), then backs up `sysram.dat` to `\\crd0\SYSRAM.BAK` and
delete+create-writes `sysram.dat` so the change survives a power cycle. Because it writes raw bytes it bypasses the
4-digit menu password and allows **spaces and lowercase**, which the built-in editor refuses. The password byte and
the flag bytes after the name are not touched.

    sh-elf-gcc $F -c nameset.c sys.S && sh-elf-gcc $F -T sdboot.ld nameset.o sys.o -lgcc -o nameset.elf
    sh-elf-objcopy -O binary nameset.elf NAMESET.BIN

## RSTNAME — restore the owner name
Restores `sysram.dat` from the `\\crd0\SYSRAM.BAK` backup NAMESET wrote. Safety net for NAMESET.

    sh-elf-gcc $F -c rstname.c sys.S && sh-elf-gcc $F -T sdboot.ld rstname.o sys.o -lgcc -o rstname.elf
    sh-elf-objcopy -O binary rstname.elf RSTNAME.BIN

## demos/
DEMO (graphics), SNAKE and KEYVIEW live in `demos/` with their own build. Copy the built `.BIN`s into
`../hbl/sdcard/HOMEBREW/`.

Earlier one-off tools (the dictionary-name mappers, the \\data0 / \\drv0 write probes, the sysram/RAM dumpers, the
superseded SETNAME) are in `../../_archive/NOR_Patch/sdload/`. The decoded dictionary table is
`../../XD-A4800/Dictionary_Map/DICTIONARY_MAP.md`.
