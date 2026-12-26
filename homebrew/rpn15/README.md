# RPN15

A programmable RPN calculator for the XD-N4800 with two modes: a scientific one modelled on the HP-15C, and one for bits and bytes modelled on the
HP-16C. It loads and runs programs for both in the format people already share them in (`.15c` and `.16c`), and you can write your own on the unit.

It is written from scratch: no HP ROM, no emulation, and nothing of HP's in here. "HP-15C" and "HP-16C" are HP's names, and this project has nothing to do with HP.

**Status: the first version runs on a real XD-N4800 (2026-12-24). The 16C mode is newer. Touching the main screen is not confirmed on a real unit: the one XD-N4800 it was tried on doesn't react to touches there in Casio's own dictionaries either. It works in the SH-4 emulator. The touch pad and the keys do everything without it.**

| As a 15C | As a 16C |
|---|---|
| ![RPN15 as a 15C](preview.png) | ![RPN15 as a 16C](preview16.png) |

## Try it
1. Copy the contents of [`card/`](card) to the SD card: two files into `HOMEBREW`, and the `RPN15` folder with six example programs, three for each mode. The folder must exist, because we know no way to create one from a program.
2. Run KEYMAP once if the card has no key map yet (see [`../keymap`](../keymap)).
3. Start `RPN15.BIN` from the launcher.

In the menu (Back or the speaker key) choose `QUADRAT.15c`. Its description says what to type: `1 ENTER 3 CHS ENTER 10 CHS`, then SHIFT + A.

## 15C or 16C
"Change to the 16C (bits and bytes)" in the menu switches, and "Change to the 15C (scientific)" switches back. The main screen and the touch pad show only
the keys of the calculator in use, and the menu lists only its programs. Each has its own stack, registers and program, which stay as they were while you use
the other one. RPN15 starts as the one you used last.

## Keys
The touch pad has all 40 keys of the calculator, in the same places, and shows the gold or blue functions after `f` or `g`. The picture on the main screen shows
the EX-word key for each one, and its keys can be tapped too. In the menu, tap a line to select it and tap it again to choose it.
If tapping the main screen does nothing, see if it works in Casio's own menus. If it does, press T in Help. The test takes 18 seconds, says when to press and when to tap, and ends with a page of numbers for a photo. The rest, as a 15C:

| Key | Does |
|---|---|
| Top row Q to P | digits 1 to 0 |
| SHIFT + A to E | labels `f A` to `f E` |
| SHIFT + S O T, L G, R Q, X V, N Y, P | SIN COS TAN, LN LOG, √x x², yˣ 1/x, eˣ 10ˣ, π |
| SHIFT + W, F, H, M, U, K, Z, I, J | LBL, FIX, HYP, MATRIX, USER, SOLVE, ∫, I, (i) |
| Up / down, left or right | R↑ / R↓, x≷y |
| Page up / down | BST / SST |
| Del, SHIFT + Del, SHIFT + Enter | ←, CLx, LSTx |
| `f`, `g` or SHIFT a second time | cancels it |
| Back | stops a program, cancels a half-typed instruction, or opens the menu |

As a 16C, the digits, arrows, Del, Enter, Back, `f`, `g` and page keys do the same, and:

| Key | Does |
|---|---|
| SHIFT + A to F | digits A to F, and the labels after GSB and GTO |
| M, N, SHIFT + M, SHIFT + N | HEX, DEC, OCT, BIN |
| SHIFT + left / right | `<` and `>`, to scroll a long number |
| SHIFT + L, Q, H | SL, SR, ASR |
| SHIFT + O, Y, X, T | OR, AND, XOR, NOT |
| SHIFT + K, Z, S, U, G | #B, MASKR, WSIZE, UNSGN, STATUS |
| SHIFT + R, V, P, W, I, J | √x, 1/x, ABS, LBL, I, (i) |

The top line shows the complement mode, the word size and the C and G flags. The blue line above the number shows X in the other bases, as far as there is room.
SHOW, WINDOW and STATUS stay on the screen until the next key, because the original shows them for as long as you hold the key.

`g P/R` (G, K) switches to program mode. The calculator's memory (stack, registers, program, settings) is saved in `RPN15\STATE.DAT` (15C) and `STATE16.DAT` (16C) when you leave and
after 15 seconds without a key, so it is still there next time.

## Programs on the card
Choose one in the menu: its description says what to type and gives an example.

| 15C | |
|---|---|
| `AREA` | root and area of a function |
| `FACTORS` | prime factors |
| `QUADRAT` | quadratic equation |

| 16C | |
|---|---|
| `BITS`, `GCD` | bit tools; greatest common divisor and least common multiple |
| `CRC16`, `CRC32` | checksums, a byte at a time |
| `SUBNET` | network address, broadcast address and number of hosts |
| `HEX2DOT`, `DOT2HEX` | internet addresses from hex to dotted decimal and back |
| `MOONLAND` | Moon Lander, a game |
| `SPEEDTST` | counts down from 10,000, to compare calculators |
| `DEMO` | `MOONLAND`, `SUBNET` and `CRC32` in one program |

`MOONLAND`, `SUBNET`, `CRC32`, `HEX2DOT`, `DOT2HEX`, `SPEEDTST` and `DEMO` were made for a video about the HP-16C. Their key codes are unchanged; only the descriptions are new.
The ones that need 32-bit words say so: type `DEC`, `32`, `f WSIZE`, `f UNSGN` first, and again after `MOONLAND`, which leaves the word size at 56.

## Programs from elsewhere
Copy `.15c` and `.16c` files (or `.txt` with one of these layouts) into the `RPN15` folder of the card. What it reads:

| Layout | Where it comes from |
|---|---|
| `001 {    42 21 11 } f LBL A` | The usual one: Torsten Manz's HP-15C Simulator and [JRPN](https://jrpn.jovial.com/), for the 16C too. UTF-8 or UTF-16. Only the key codes between the braces count; title, description and labels (`#T:`, `#D:`, `#L`) are shown |
| `001-42,21,11` | listings in the style of the manual |
| <code>&#124; 003 &#124; STO .0 &#124; 44,.0 &#124;</code> | tables in Markdown or Org files, with a column of key codes |

Not read: memory dumps of the DM15, and listings with only key names and no key codes. Programs you save on the unit are `.15c` or `.16c` files that the simulators can read.

**Licences.** Many published programs say nothing about their licence, and some collections say "all rights reserved". That is no problem for using them on
your own unit, but it is for passing them on, so only programs written for this project are included here.

## How close is the 15C?
Everything on the 15C's keyboard is there: programs with labels, subroutines, flags and tests, SOLVE, ∫, complex numbers, matrices, statistics, USER mode, error numbers.

It was compared with JRPN's own test list of 89 published programs. All 89 load. 65 of them come with expected answers, and **62 of those 65 match
completely**. In the other three the main answers are right and one small figure differs: what JRPN has as 1e-16 is exactly 0 here, the leftover f(x) of a SOLVE is
1.7e-9 instead of 5.5e-11, and the error estimate of a nested integral is 5e-5 instead of 1e-6.

Known differences from a real 15C:
- **Last digit.** Numbers are decimal with 10 digits, as on the 15C, and every function gives the exact answer rounded to 10 digits. The 15C is itself off by one in the last digit now and then, and those errors are not copied.
- **SOLVE and ∫** use the methods HP described, but not HP's exact steps. The answers agree to the accuracy asked for; the last digits, Y and Z can differ.
- **Room.** Up to 999 program lines, and 200 registers and matrix elements together. The original has 64 registers that programs share. `g MEM` shows the highest register, the free elements and the program lines.
- **Speed.** It is thousands of times faster (about 38,000 lines a second in the emulator). Programs that wait by counting in a loop don't wait. PSE still takes a second.
- SCI and ENG show all the digits you ask for; the 15C stops at 6 after the point.
- The self-tests that the 15C has on its ON key are missing.

## How close is the 16C?
Everything on the 16C's keyboard is there: word sizes from 1 to 64 bits, unsigned, 1's and 2's complement, shifts, rotates, masks, double-length × and ÷,
floating point, 203 program lines that share their memory with the registers, windows and scrolling.

[SN16C](https://github.com/GigaRip/SN16C) publishes recordings of what the original HP-16C firmware shows after each key. RPN15 shows the same in all
**5,332 key sequences (150,409 keys)** that were compared, and gives the 704 displays and flags that SN16C lists from the owner's handbook. 14 published `.16c`
programs load and save without losing a line.

Known differences from a real 16C:
- **FLOAT to whole numbers.** In 4 more of the recorded sequences the original is off by one in the last bit when it changes a decimal number to a whole one. RPN15 rounds it exactly.
- **f or g twice** cancels it. On the original it stays on.
- **Speed**, as above. Self-tests on the ON key are missing.

## Inside
- `core/` is the calculator, plain C without screen, keys or files, so it also builds on a PC: `num.c` decimal numbers with 18 digits inside, `calc.c` the 15C's stack and all
  its keys, `calc16.c` the same for the 16C, `prog.c` program files. The unit's ROM has decimal routines too, but these don't need them and give the same answers everywhere.
- `hal/` is the EX-word: screen, keys, touch pad and main touch screen ([`../sdload/maintouch.h`](../sdload/maintouch.h)), card, menus.
- It is a [big program](../big), so XD-N4800 only. `./build.sh` builds it.
- `tests/run.sh` runs all the tests in about a minute: 154,000 calculations against exact mathematics, 24,000 whole-number ones for the 16C, 3,108 key sequences, program files, the same 33,862 lines of
  answers from the PC and from the unit's processor in the emulator, and typed sessions with the real ROM, launcher and card, including a full card and a missing folder.
  With a copy of [JRPN](https://github.com/zathras/jrpn) (GPL-3, not included) it runs the published programs too, and with a copy of [SN16C](https://github.com/GigaRip/SN16C) the 16C's recordings and handbook examples.
