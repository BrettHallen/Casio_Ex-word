# Forth on the EX-word

A standard Forth for the **XD-N4800**: type words and see the result, write programs in a small editor on the unit itself, and save and load them from the card.
It is [pForth](https://github.com/philburk/pforth) by Phil Burk and others, with our screen, keys, touch pad and card code. Text only for now.

**Status (2026-12-24): works in the emulator, not yet run on a unit.**

![Forth and its touch pad](preview.png)

## Try it

You need the Homebrew Launcher and a key map made by [KEYMAP](../keymap) (`KEYMAP.DAT` in `\HOMEBREW\`).

1. Copy both folders in [`card/`](card) to the card root. `\HOMEBREW\` gets `FORTH.BIN` and `FORTH.BIG`, and `\FORTH\` is the folder for your programs.
   Forth can't make that folder itself.
2. Start FORTH from the launcher. You should see its name and a cursor.
3. Type `2 3 + .` and press 訳/決定 (KETTEI). It answers `5 ok`.
4. Type `LOAD GUESS`, then `GUESS`, for a small number game.
5. `BYE` goes back to the launcher.

Things to check the first time: letters, SHIFT symbols and the pad all type what they should; 戻る stops `: X BEGIN AGAIN ; X`; a file made with `EDIT TEST` is
there in `FILES`; and after `BYE` the launcher and the dictionary still work.

**If it freezes,** press RESET, or take the batteries out for a minute. It writes nothing to the flash, and on the card only to `\FORTH\`. Settings changed since the
last power-off could be lost.

## Keys

| Key | Does | With SHIFT |
|---|---|---|
| A-Z | capital letters (`abc` on the pad: small letters). Forth takes either | digits and symbols, below |
| 訳/決定 | Enter | |
| 削除 | delete backwards | delete forwards |
| left, right | move in the line | start and end of the line |
| up, down | lines typed before | |
| page up, page down | look back at lines that scrolled off (the last 1,000) | sent to the program |
| 戻る | stop the program; at the prompt, empty the line | Esc |
| 音声 | change the pad between symbols and words | |

Tap SHIFT for one symbol, or hold it for several. The bottom line shows `SHIFT` while it is on. It is the layout of [GW-BASIC](../gwbasic), except for
`!` on B and `@` on V.

| Q | W | E | R | T | Y | U | I | O | P |
|---|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 0 |

| A | S | D | F | G | H | J | K | L |
|---|---|---|---|---|---|---|---|---|
| = | + | - | * | / | ( | ) | " | : |

| Z | X | C | V | B | N | M |
|---|---|---|---|---|---|---|
| < | > | ; | @ | ! | . | ? |

**The touch pad** has all digits and symbols. With SHIFT, `&` `|` `_` `'` on the pad give `%` `^` `~` `` ` ``. `CMD` turns to a page of Forth words, where `WORDS`, `FILES`
and `.S` also press Enter.

## Files

| Word | Does |
|---|---|
| `EDIT name` | opens the editor, on a new file if there is none with that name |
| `LOAD name` | compiles the file, as if you had typed it |
| `LIST name` | shows the file |
| `FILES` | lists `\FORTH\` |
| `DELETE name` | deletes the file, without asking |

`.FTH` is added to a name without a dot. In the editor the arrows and page keys move, SHIFT + left and right go to the start and end of the line, and 戻る leaves; it asks
first if there is something to save.

A save goes to `SAVE.TMP` first and is read back before the old file is replaced. If the card fills up, the old file is still there. After a power cut in the middle
of a save, look in `SAVE.TMP`.

Three examples are in `\FORTH\`: `GUESS`, `LIFE` (Conway's Game of Life) and `SIEVE` (a classic speed test). They start with `anew`, which removes the
earlier copy when you load a file again.

You can also write programs on a computer: plain text, lines of up to 255 characters. A tab becomes spaces when the file is opened in `EDIT`.

## What is in it

pForth 2.2.0 with its usual Forth files, about 775 words: the ANS core words, exceptions, locals, file access, `ALLOCATE`, strings, `SEE`, `WORDS.LIKE`, structures and more.
The [pForth manual](https://www.softsynth.com/pforth/) describes them. Added or different here:

- `AT-XY` (column, row; the screen is 80 x 25), `PAGE`, `MS`, `TIME&DATE`, `MS@` (a millisecond clock, in steps of about 8) and `ELAPSED` (`MS@ ... ELAPSED` prints the time in between).
- `KEY` gives `K-UP`, `K-DOWN`, `K-LEFT`, `K-RIGHT` and, with SHIFT, `K-HOME`, `K-END`, `K-PRIOR`, `K-NEXT`.
- Colours with ANSI codes: `27 EMIT ." [31m"` is red, `[0m` normal.
- `TRACE-STACK ON` shows the stack after every line, as pForth does on a PC.
- Numbers are 32 bits. `$ FF` and `$FF` are hexadecimal.

**Mistakes give an error, not a crash.** pForth trusts a program, and on a PC the operating system catches a bad address. Here nothing would: `0 @` would freeze
the unit. So before each step this version checks addresses, both stacks, return addresses and division by zero. A program can read RAM and ROM, but write only in its own 2 MB,
and hardware registers are refused. A program can still spoil its own dictionary; `BYE` and starting again puts that right.

## Limits

- No floating point, graphics or sound yet.
- About 600 KB for your words and their data, and a separate area for `ALLOCATE`.
- A data file is written to the card at `CLOSE-FILE` or `FLUSH-FILE`, or at `BYE`. The largest file is 1 MB, or 256 KB in `EDIT`.
- `SAVE-FORTH` writes a dictionary file, but nothing here can load one.
- 戻る can't stop a program that catches every error with `CATCH` in an endless loop.
- XD-N4800 only, because of the [loader](../big).

## Build and test

`./build.sh` needs `gcc-sh-elf`, `binutils-sh-elf`, `libnewlib-sh-elf-dev`, `gcc-multilib` and `python3`. It first compiles pForth for the PC, with 32-bit big-endian data,
to turn the Forth files into the dictionary that goes into `FORTH.BIG` (`tools/mkdic.sh`).

`tests/run.sh path/to/C468_NOR.BIN` takes about two minutes and needs Python's Pillow too. It uses GW-BASIC's SH-4 emulator with the unit's own ROM:

- **8 of pForth's own test files** run on the SH-4 build and on plain pForth on the PC. The two outputs must be the same.
- **13 typed sessions** with the real screen, key map, touch pad and card code: mistakes, the back key, line editing, the editor, the examples, a full card, no `\FORTH\` folder,
  no key map, and from the real launcher and back. The emulator stops on writes to flash, to any other folder, and to RAM that isn't ours.

| Folder | What it is |
|---|---|
| `core/` | pForth, unchanged except for three hooks marked `EX-word`: two in `pf_inner.c` (the checks, the back key) and one in `pf_text.c` (their messages) |
| `hal/` | our part: screen, keys, pad and clock (`ex_term.c`), card (`ex_card.c`), editor (`ex_edit.c`), checks (`ex_guard.c`), extra words (`ex_words.c`, `ex.fth`), start and end (`ex_main.c`) |
| `tools/` | makes the dictionary |

## Sources

- `core/`: [philburk/pforth](https://github.com/philburk/pforth), commit `e561763`. Its licence (0BSD: use, change and pass on freely) is in [`core/license.txt`](core/license.txt).
- `hal/font.h`: the 6x12 font of the X Window System (public domain), as in GW-BASIC.
