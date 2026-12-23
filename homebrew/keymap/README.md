# KEYMAP: teach the homebrew programs your keyboard

The key codes differ between EX-word models. KEYMAP asks you to press each key once and saves the answers on the SD card,
where any homebrew program can read them. EXZIM is the first to use it.

**Status: the first version ran on an XD-N4800 (2026-12-23). The second set of cursor keys, the speaker key, the touch pad
space bar and the XD-N4800 dimming fix came after that and are tested in a PC build and an SH-4 emulator only.**

![KEYMAP asking for Q](preview.png)

## Use

1. Copy `KEYMAP.BIN` to `\HOMEBREW\` on the card and run KEYMAP from the Homebrew Launcher.
2. Press each key as it lights up in blue: ENTER (訳/決定) and DEL (削除) first, then the letters row by row, then the
   space key, Shift, the right-hand cursor keys, 音声 (the speaker key), 戻る, page up/down and the left-hand cursor keys.
3. Press ENTER to save.

Once they are mapped, **ENTER skips** a key you don't have and **DEL goes back** one key. At the end, 戻る leaves without
saving. If you press nothing for 2 minutes, KEYMAP leaves without saving.

Run it once per card, and again if you move the card to a different model. There is no space bar, so pick one when
KEYMAP asks for SPACE: tap the touch pad below the keyboard (XD-A4800 and XD-N4800), or press any spare key, such as `− &`
right of M.

The XD-N4800 has cursor keys around both speakers. Press ENTER to skip the left-hand set if your model has only one.
The screen stays bright while KEYMAP waits.

## The key map file

`\HOMEBREW\KEYMAP.DAT` is the only file KEYMAP writes. It has one byte per key: KEYSC word × 16 + bit, 60 (hex) for
the touch pad, or FF if skipped.

| Byte | Key |
|---|---|
| 0-25 | A-Z |
| 26-31 | space, delete, Enter, Shift, up, down |
| 32 | always `K` (marks the file as a key map) |
| 33-37 | left, right, page up, page down, back |
| 38 | speaker key (音声) |
| 39-42 | left-hand cursor keys: up, down, left, right |

Bytes 0-32 are the same as the `ZKEYS.DAT` that the first version of EXZIM made. New keys can be added at the end without
breaking old files or old programs.

## Use it in your own program

Include [`keymap.h`](keymap.h) after `lcd.h` and the `sys_*` prototypes:

    u8 map[KM_SIZE];
    if (!keymap_load(KM_FILE, map)) { /* no key map: ask the user to run KEYMAP */ }
    k = keymap_find(map, word * 16 + bit);      /* K_A + 0..25, K_SPACE, K_ENTER, ... or -1 */
    k = keymap_fold(k);                         /* if both sets of cursor keys should do the same */

`../exzim/exzim.c` shows the key scanning that goes with it (`raw_key`). If `map[K_SPACE] == KM_TOUCH`, poll `os_touch()` from
[`../sdload/oswake.h`](../sdload/oswake.h). That file also has `os_wake()`, which brightens a dimmed screen.

## Build and test

`./build.sh` needs `gcc-sh-elf` and `binutils-sh-elf`. `tests/run.sh` runs KEYMAP in a PC build and in the SH-4 emulator with
scripted key presses, compares the screens and checks the saved file.
