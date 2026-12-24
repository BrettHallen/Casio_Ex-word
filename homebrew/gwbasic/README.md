# GW-BASIC on the EX-word

Microsoft's GW-BASIC running on the **XD-N4800**. You can type, edit, run, save and load programs, with symbols on the small touch screen. Graphics fill
the screen, and `SOUND`, `PLAY` and `BEEP` play on the built-in speaker.

**Status (2026-12-24): runs on an XD-N4800,** including full-screen graphics. Sound came after that. Its sound code
works on the unit ([SNDTEST](../sound)), but `SOUND`, `PLAY` and `BEEP` themselves have only been tested in an SH-4 emulator so far.

![GW-BASIC and its touch pad](preview.png)

## Try it

You need the Homebrew Launcher and a key map made by [KEYMAP](../keymap) (`KEYMAP.DAT` in `\HOMEBREW\`).

1. Copy both folders in [`card/`](card) to the card root. `\HOMEBREW\` gets `GWBASIC.BIN` and `GWBASIC.BIG`, and `\BASIC\` is the folder for your programs.
   GW-BASIC can't make that folder itself.
2. Start GWBASIC from the launcher. You should see `Ok` and a cursor.
3. Type `LOAD "GUESS` and press 訳/決定 (KETTEI), then `RUN`. GUESS is a small number game.
4. 戻る stops a program. `SYSTEM` goes back to the launcher.

Things to check the first time: letters, SHIFT symbols and the pad all type what they should; `SAVE "TEST` followed by `FILES` shows `TEST.BAS`; and
after `SYSTEM` the launcher and the dictionary still work.

**If it freezes,** press RESET, or take the batteries out for a minute. It writes nothing to the flash, and on the card only to `\BASIC\`. Settings changed since the
last power-off could be lost.

## Keys

| Key | Does | With SHIFT |
|---|---|---|
| A-Z | capital letters (`abc` on the pad: small letters) | digits and symbols, below |
| 訳/決定 | Enter | |
| 削除 | delete backwards | delete forwards |
| arrows | move anywhere on the screen | left and right: a whole word |
| page up, page down | look back at lines that scrolled off, below | start of the screen, end of the line |
| 戻る | stop the program (Ctrl+Break) | Esc |
| 音声 | change the pad between symbols and words | |

Tap SHIFT for one symbol, or hold it for several. The bottom line shows `SHIFT` while it is on.

| Q | W | E | R | T | Y | U | I | O | P |
|---|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 0 |

| A | S | D | F | G | H | J | K | L |
|---|---|---|---|---|---|---|---|---|
| = | + | - | * | / | ( | ) | " | : |

| Z | X | C | V | B | N | M |
|---|---|---|---|---|---|---|
| < | > | ; | $ | , | . | ? |

**To read what scrolled off the top,** for example after a long `LIST`, press page up. Page up and page down move a page, the up and down arrows one line. 訳/決定 or 戻る
returns, and so does typing. The last 1,000 lines are kept, also while a program runs. `CLS` doesn't add the screen it clears, and `WIDTH` starts again from nothing.
In a graphics screen there is no looking back.

**The touch pad** has all the digits and symbols, `ESC`, `INS` (insert), and `SPC` (space). `CMD` turns to a page of BASIC words, where `RUN`, `FILES` and `CONT` also press Enter.
SHIFT and a digit on the pad is F1 to F10, the row at the bottom of the screen. `KEY OFF` hides that row.

**To change a line,** move the cursor to it, change it, and press 訳/決定 with the cursor still on that line.

## Graphics

![SHAPES](shapes.png)

`SCREEN 1` (320 x 200, 4 colors) and `SCREEN 2` (640 x 200, black and white) work, with `PSET`, `PRESET`, `LINE`, `CIRCLE`, `PAINT`, `DRAW`, `GET`, `PUT`, `POINT`
and `COLOR`. A picture is drawn at 512 x 320, the full height of the screen. It is a little wider than on a PC monitor, so circles look slightly flat. Only the parts that change are redrawn.
The help line at the bottom isn't shown over a picture; a red mark at the right edge means that SHIFT is on.

Two programs in `\BASIC\` try it out:

- `SHAPES` shows the commands above in three pictures. Any key goes on.
- `SPEED` measures pauses, `SOUND` timing and speed, then moves a box across the screen.

## Sound

`BEEP`, `SOUND` and `PLAY` work as on a PC, with one voice. `TUNE` in `\BASIC\` tries all three.

- The first note after a silence comes about a quarter of a second late, because the sound chip has to be switched on. It is switched off again after 20 seconds without a note.
- `PLAY "MB"` plays in the background while the program goes on.
- Tones of 8,000 hertz and more are silent but take their time. Games such as DONKEY.BAS use `SOUND 20000,1` as a pause.
- If the sound hardware can't be used, programs run as before, without sound.
- There is no volume setting yet.

## Programs from a computer

Put `.BAS` files in `\BASIC\` with names of up to 8 letters. GW-BASIC's own files and plain text both load. `SAVE "NAME",A` saves as plain text.

A save goes to `SAVE.TMP` first and is read back before the old file is replaced. If the card fills up, the old file is still there. After a power cut in the middle
of a save, look for the program in `SAVE.TMP`.

## Limits

- It is the 1983 version. `TIMER`, `VIEW` and `WINDOW` came later, and `TIMER` is an ordinary variable here, so it is always 0. Use `TIME$`.
- A program and its variables share about 60 KB, as on a PC.
- No printer and no serial port. `LPRINT` gives `Device Unavailable`.
- `Disk not Ready` on `SAVE` usually means that the `\BASIC\` folder is missing.
- A data file is written to the card at `CLOSE`, not before.
- Programs run much faster than on a PC of 1983. The exception is a `FOR` loop with nothing in it, which programs use as a pause: each turn takes
  1/1000 second, about as on that PC, so `FOR I=1 TO 1000:NEXT` waits one second. Pauses made in another way will be too short.
- XD-N4800 only, because of the loader.

## Build and test

`./build.sh` needs `gcc-sh-elf`, `binutils-sh-elf`, `libnewlib-sh-elf-dev` and `python3`. `tests/run.sh path/to/C468_NOR.BIN` needs `cc` and Python's Pillow too, and takes about two minutes. It runs, in an SH-4 emulator
with the unit's own ROM:

- **21 recorded sessions** from the original project, compared byte for byte. The 1983 Microsoft code produced the recordings. The printer and serial sessions
  are left out, as those devices don't exist here.
- **17 typed sessions** with the real screen, key map, touch pad and card code: editing, looking back, pauses, graphics, sound, stopping, saving, a full card, no `\BASIC\` folder, no key map, and from the
  real launcher and back. The pictures are compared, pixel by pixel, with BASIC's own points, and the pitch and length of the notes that reach the speaker are measured. The emulator stops on writes to flash, to any other folder, and to RAM that isn't ours.

| Folder | What it is |
|---|---|
| `core/` | the interpreter, unchanged except for one line in `screen.c` (marked `EX-word`) that hands over each line before it scrolls off |
| `hal/` | our part: screen, keys, pad and clock (`ex_term.c`), sound (`ex_sound.c`, on top of [`../sdload/sound.h`](../sdload/sound.h)), card (`ex_card.c`), start and end (`ex_main.c`) |

## Sources

- `core/`, `hal/hal.h` (one function added) and `tests/golden/`: [adocarreno/gw-basic-win64](https://github.com/adocarreno/gw-basic-win64), commit `4c1d4a1`. MIT licence, see [`LICENSE`](LICENSE).
- `hal/font.h`, made by `tools/mkfont.py`: the 6x12 font of the X Window System (public domain) and [font8x8](https://github.com/dhepper/font8x8) (public domain).
