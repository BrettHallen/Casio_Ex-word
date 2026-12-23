# EXZIM: play Zork and other text adventures on the EX-word

EXZIM runs Infocom-style text adventures (Z-machine version 3) from the Homebrew Launcher. The card folder here includes
Zork I, II and III, Adventure (Colossal Cave), Tristam Island and five smaller free games. [GAMES.md](GAMES.md) lists them
with their licences and sources.

**Status (2026-12-23): tested on a PC and in an SH-4 emulator only. Not run on an EX-word yet.**

![Zork I in the PC build](preview.png)

## Play

1. Copy the two programs in `sdcard/HOMEBREW` to `\HOMEBREW\` and the `sdcard/GAMES` folder to the root of your card.
2. Open the Homebrew Launcher and run [KEYMAP](../keymap) once. It asks you to press each key and saves the answers on
   the card. Run it again if the card moves to a different model.
3. Run EXZIM. Without a key map it tells you to run KEYMAP and goes back to the launcher.
4. Choose a story with up/down and press Enter. Left/right moves a page at a time if the list is longer than the screen.

| Key | In a game |
|---|---|
| A-Z | letters |
| the key or touch pad you chose in KEYMAP | **space** |
| 削除 | delete |
| 訳/決定 (big round key) | Enter |
| シフト, then Q-P | digits 1-0, as printed on the keys |
| シフト, then A / K | `.` / `?`, as printed |
| シフト, then H / J / L / space | `,` / `"` / `'` / `-` (not printed) |
| Up / Down (either set of cursor keys) | bring back the last command / clear the line |

The cursor changes from `_` to `^` while Shift is waiting for a key. When KEYMAP asks for SPACE,
tap the touch pad below the keyboard to make it the space bar (XD-A4800 and XD-N4800), or press any spare key, such as
[− &] right of M.

`save` and `restore` use one file per story (`\GAMES\ZORK1.SAV`), and a new save replaces the old one. `quit` returns to the
story list. When the screen shows `[MORE]`, press any key.

## Small panel

On the XD-N4800 the touch panel above the keyboard (the XD-B and XD-D models have it too, but that is untested) shows the room, score and moves (or the time, in games that use a clock), and
under that what you are carrying:

![Zork I with the small panel, in the PC build](panel.png)

It is updated after every command and shows only what you carry yourself, never what is lying around. The contents of something you carry aren't listed,
and a very long list ends in "...". If you made the touch pad the space bar in KEYMAP, that pad is this panel: tap anywhere on it for a space.

Version 3 has no standard way to say which object is the player, so EXZIM works it out from the first thing the game moves into
the first room. That is right for nine of the ten games here. Dark Pit doesn't keep its inventory as objects at all, so for that one the
space stays empty and you have to type `inventory`.

EXZIM puts the OS's picture back when it ends. On models without the panel the code stays off and nothing else changes.
**Not tried on a unit yet.** Worth checking there: that the panel is still drawn after the screen has dimmed and woken, and that the OS's
picture is back after leaving.

## Limits

- Version 3 stories only (`.Z3`), with 8.3 file names. The list is sorted by name and holds up to 200.
- The story's changeable memory has to fit beside the program: up to 13,956 bytes. Adventure, the biggest on the card,
  needs 12,720. EXZIM says so if a story is too big.
- No split screen, sound or transcript. No kanji.
- The screen stays bright for 5 minutes after a keypress, then dims until the next one. This and the touch pad need firmware
  addresses, known for the XD-A4800 and XD-N4800 only; other models dim after a minute. If the unit powers off, unsaved progress is lost, so save often.

## How it works

Everything shares the launcher's 30 KB window: about 12 KB of program and font, the story's changeable memory, the
screen text, a 640-word stack (Zork I peaked at 128 in testing), and a cache of 256-byte pages in whatever is left. The rest of the
story is read from the card as needed: usually 30-50 page reads per command for Zork I, which gets 13 pages. Adventure gets 7 and needs about the same. EXZIM writes only
`\GAMES\*.SAV`. It never writes to internal storage or flash.

The interpreter was written for this project and shares no code with others. Existing ones such as Frotz are built for
systems with a C library and far more memory.

## Build and test

`./build.sh` needs `gcc-sh-elf` and `binutils-sh-elf`. `tests/run.sh` plays a scripted session in the PC build and in an
SH-4 emulator, checks that the screens match, and compares the game text with Frotz.
It then plays a game with the small panel on, including save and restore, with the OS's own panel code from the XD-N4800 dump running in the emulator.
`tests/check_calls.py`, run by `build.sh`, guards against a linker problem described there.

## Zork files

`ZORK1.Z3`, `ZORK2.Z3` and `ZORK3.Z3` are the compiled files from github.com/historicalsource/zork1, zork2 and zork3,
released by Microsoft under the MIT licence in November 2025 (`sdcard/GAMES/LICENSE.TXT`). Other Infocom games are not covered by it.
