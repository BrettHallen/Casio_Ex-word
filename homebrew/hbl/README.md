# HBL: Homebrew Launcher

Start it with the **SDLDR add-in** (installed over USB, works on the XD-N4800) or with SDLOAD patched into the cj136m slot
(類語例解辞典, XD-A4800). Setup steps are in the [main README](../../README.md#running-homebrew-sdldr--homebrew-launcher).

HBL is an SDBOOT program. It lists the programs in `\\crd0\HOMEBREW\*.BIN` and runs the one you pick.
Nothing is written to the unit by the launcher itself.

## Card layout (copy the contents of `sdcard/` to the card root)
    SDBOOT.BIN             <- HBL itself (the launcher)
    OWNER.TXT              <- owner name used by NAMESET (one line, e.g. "Clueless Engineer")
    HOMEBREW/DEMO.BIN      <- plasma / bouncing balls / starfield (demo thread, ../sdload/demos)
    HOMEBREW/SNAKE.BIN     <- snake game (demo thread)
    HOMEBREW/KEYVIEW.BIN   <- live key-scan viewer (demo thread)
    HOMEBREW/SUBSCR.BIN    <- XD-B, XD-D and XD-N: test card and sketch pad on the small touch panel (../sdload/demos)
    HOMEBREW/WHOAMI.BIN    <- show owner name + 4-digit password (read-only)
    HOMEBREW/NAMESET.BIN   <- set the owner name from OWNER.TXT (spaces + lowercase OK)
    HOMEBREW/RSTNAME.BIN   <- restore the owner name from FUNCSET.BAK / SYSRAM.BAK (NAMESET's backups)
    HOMEBREW/EXPLR.BIN     <- file explorer: browse volumes, hex/text/.gra viewer (read-only, ../explr)
    HOMEBREW/EXPLRCP.BIN   <- same explorer + Right on a file = copy it to the card root (never overwrites)

## Use
Open **SD Loader (Homebrew Launcher)** in the Library, or 類語例解辞典 on a patched XD-A4800. **Cursor up/down = choose, page up/down = jump a page, a letter = jump to the first program starting with it, 訳/決定 = run.**
The letter keys need the key map that `KEYMAP.BIN` (`../keymap/`) saves as `HOMEBREW/KEYMAP.DAT`: run KEYMAP once per card. Without it
the launcher says so and the other keys work as before.
When the list is longer than the screen, "N more above" / "N more below" with a small arrow shows how many programs are out of view.
The last item, "[ Back to menu ]", exits. The launcher also exits after 3 minutes idle.
When a program exits you come back to the launcher list.

The list hides the hidden files macOS writes on the card (AppleDouble `._NAME.BIN` forks and any name
starting with `.` or `_`), so they don't clutter the menu.

## Program format (unchanged from SDBOOT, so programs also run alone as SDBOOT.BIN)
16-byte header `EXWSDBOOT1` + 6 zero bytes, code linked at 0x74000810 (../sdload/sdboot.ld), no .bss,
`int entry(u32 *os_arg, u32 dispatcher)`, return -2 for a clean exit. 8.3 file names. **Max 0x7800 bytes** (the whole window from 0x74000800).

## How it works
`entry.S` saves the OS caller's r8-r14/PR and calls `hbl_main`. To run a program, HBL checks its header and size and
copies a 0x104-byte run stub onto the OS stack (0x400 below that saved frame, outside the 0x74000000 window, so the
program can't overwrite it). The stub reads the program over the launcher at 0x74000800, flushes the caches
(ocbwb/icbi + synco) and calls it. When the program returns, the stub reloads `\\crd0\SDBOOT.BIN` (the launcher)
and re-enters it on the original frame, so you are back in the list. "[ Back to menu ]" returns -2 to the OS.
If a load fails, the stub returns -2 to the OS instead. Scratch: names at 0x74006000.

## Build
Run `./build.sh` (needs `gcc-sh-elf`). It builds `HBL.BIN` and
copies it to `sdcard/SDBOOT.BIN`. The programs are built in `../sdload/` (WHOAMI, NAMESET, RSTNAME),
`../sdload/demos/` (DEMO, SNAKE, KEYVIEW, SUBSCR) and `../explr/` (EXPLR, EXPLRCP); copy their `.BIN`s into `sdcard/HOMEBREW/`.
