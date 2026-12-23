# SD card demos (XD-A4800, run by SDLOAD from 類語例解辞典)

Both programs are ordinary SDBOOT.BIN images (16-byte `EXWSDBOOT1` header, code at 0x74000810, see `../sdboot.ld`).
They only draw on the LCD and read the keys: no syscalls, no writes to flash, internal storage or the SD card.

| File | What it does | Exit |
|---|---|---|
| `DEMO.BIN` | Demo reel that loops: title card with a rainbow sweep, full-screen plasma (12 s), 7 shaded bouncing balls with gravity (15 s), starfield + "THANKS FOR WATCHING" (12 s) | press 訳/決定 at any time |
| `SCREEN.BIN` | Visible-area test: red border = full 528x320 frame, labelled lines every 10 px. The last y label you can see is the visible height | 訳/決定 |
| `SNAKE.BIN` | Snake game steered with the cursor keys (map in `keys.h`): eat red dots to grow, speeds up as you score. UP = play again after a crash | 訳/決定 at any time |
| `KEYVIEW.BIN` | Live view of the key scan words KEYSC[0..5] at 0xA44B0000, with a log of each press as `W<word> B<bit>` (訳/決定 = W3 B6) | hold 訳/決定 for 3 s |
| `SUBSCR.BIN` | XD-B, XD-D and XD-N models: a test card, then a sketch pad, on the small touch panel above the keyboard ([how it works, and how to test a new model](../../../XD-N4800/NOR_findings/sub_screen.md)). The first version worked on the XD-N4800; this one has only run in an emulator. Not for the XD-D5900MED, which stays stock | any key or a touch, then EXIT on the panel or 訳/決定 |

## Run one
1. Copy the file to the root of the SD card and rename it `SDBOOT.BIN` (replace the old one).
2. Put the card in the EX-word, open 類語例解辞典 ([F] in メニュー 国語系).

With the Homebrew Launcher (`../../hbl/`) as SDBOOT.BIN, copy them unchanged into `\HOMEBREW\` on the card
(`HOMEBREW/DEMO.BIN`, `HOMEBREW/KEYVIEW.BIN`) and pick them from its list. Launcher limit: 0x7800 bytes per program; the launcher calls the program and reloads itself when it returns -2.

## Notes
- The whole 528x320 frame is visible (SCREEN.BIN photo). The cut-off text Brett first saw was the launcher's help line.
- Screen dimming: our key reads go straight to the hardware, so the OS never sees a keypress. `oswake.h` calls the
  OS's own activity pair (undim + restart the 60 s dim countdown) on every fresh keypress, so any key brightens the
  screen again, as in the OS. The addresses for the XD-A4800 and XD-N4800 are in `../oswake.h`, guarded by the first
  code words, so on other firmware nothing happens.
  Waking sends LCD commands (0xB9 = backlight PWM), so poll between frames, never in the middle of a pixel stream.
  Don't mask interrupts instead: with SR.IMASK=15 the keys stop updating (DEMOB test, removed).
- Timing comes from the RTC seconds register (0xA413FEC2). DEMO measures its loop speed against it while the title is up,
  so the balls and stars run at about the same pace whatever the CPU clock is. The plasma runs as fast as the LCD bus allows.
- The sh-elf libgcc has no `-m4a-nofpu` divide helper, so `demo.c` has its own `idiv()`. Avoid `/` and `%` by
  non-constant signed values in SDBOOT code, or the link fails with `___sdivsi3_i4i`.
- No `.bss`: SDLOAD doesn't zero it. Initialised statics are fine (they're in the loaded image, which is RAM).
- Key map (KEYVIEW, 2026-12-20): Up W3 B14, Down W3 B7, Left W3 B15, Right W4 B7, Page up W1 B15, Page down W2 B7,
  訳/決定 W3 B6. `keys.h` compares against an idle snapshot, so key polarity doesn't matter.
- PC preview: `tests/run.sh [demo|snake]` builds `demo.c` (or `snake.c`, steered by an autopilot) against `tests/host_lcd.h` (fake LCD and clock) and writes frames to
  `tests/frames/*.ppm`. `preview.png` is a contact sheet from it.

## Build
`./build.sh` (needs gcc-sh-elf, binutils-sh-elf). `Makefile.dist` builds DEMO and KEYVIEW only.
