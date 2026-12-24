# RPN15

A programmable RPN calculator for the XD-N4800, modelled on the HP-15C. It loads and runs HP-15C programs in the format people already
share them in (`.15c`), and you can write your own on the unit.

It is written from scratch: no HP ROM, no emulation, and nothing of HP's in here. "HP-15C" is HP's name, and this project has nothing to do with HP.

**Status: works in the SH-4 emulator; not yet run on a real unit.**

![RPN15](preview.png)

## Try it
1. Copy the contents of [`card/`](card) to the SD card: two files into `HOMEBREW`, and the `RPN15` folder with three example programs. The folder must exist, because we know no way to create one from a program.
2. Run KEYMAP once if the card has no key map yet (see [`../keymap`](../keymap)).
3. Start `RPN15.BIN` from the launcher.

In the menu (Back or the speaker key) choose `QUADRAT.15c`. Its description says what to type: `1 ENTER 3 CHS ENTER 10 CHS`, then SHIFT + A.

## Keys
The touch pad has all 40 keys of the 15C, in the same places, and shows the gold or blue functions after `f` or `g`. The picture on the main screen shows
the EX-word key for each one. The rest:

| Key | Does |
|---|---|
| Top row Q to P | digits 1 to 0 |
| SHIFT + A to E | labels `f A` to `f E` |
| SHIFT + S O T, L G, R Q, X V, N Y, P | SIN COS TAN, LN LOG, √x x², yˣ 1/x, eˣ 10ˣ, π |
| SHIFT + W, F, H, M, U, K, Z, I, J | LBL, FIX, HYP, MATRIX, USER, SOLVE, ∫, I, (i) |
| Up / down, left or right | R↑ / R↓, x≷y |
| Page up / down | BST / SST |
| Del, SHIFT + Del, SHIFT + Enter | ←, CLx, LSTx |
| Back | stops a program, cancels a half-typed instruction, or opens the menu |

`g P/R` (G, K) switches to program mode. The calculator's memory (stack, registers, program, settings) is saved in `RPN15\STATE.DAT` when you leave and
after 15 seconds without a key, so it is still there next time.

## Programs from elsewhere
Copy `.15c` files (or `.txt` with one of these layouts) into the `RPN15` folder of the card. What it reads:

| Layout | Where it comes from |
|---|---|
| `001 {    42 21 11 } f LBL A` | The usual one: Torsten Manz's HP-15C Simulator and [JRPN](https://jrpn.jovial.com/). UTF-8 or UTF-16. Only the key codes between the braces count; title, description and labels (`#T:`, `#D:`, `#L`) are shown |
| `001-42,21,11` | listings in the style of the manual |
| <code>&#124; 003 &#124; STO .0 &#124; 44,.0 &#124;</code> | tables in Markdown or Org files, with a column of key codes |

Not read: memory dumps of the DM15, and listings with only key names and no key codes. Programs you save on the unit are `.15c` files that the simulators can read.

**Licences.** Many published programs say nothing about their licence, and some collections say "all rights reserved". That is no problem for using them on
your own unit, but it is for passing them on, so only programs written for this project are included here.

## How close is it?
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

## Inside
- `core/` is the calculator, plain C without screen, keys or files, so it also builds on a PC: `num.c` decimal numbers with 18 digits inside, `calc.c` the stack and all
  the keys, `prog.c` program files. The unit's ROM has decimal routines too, but these don't need them and give the same answers everywhere.
- `hal/` is the EX-word: screen, keys and touch pad, card, menus.
- It is a [big program](../big), so XD-N4800 only. `./build.sh` builds it.
- `tests/run.sh` runs all the tests in under a minute: 154,000 calculations against exact mathematics, 3,103 key sequences, program files, the same 21,737 lines of
  answers from the PC and from the unit's processor in the emulator, and typed sessions with the real ROM, launcher and card, including a full card and a missing folder.
  With a copy of [JRPN](https://github.com/zathras/jrpn) (GPL-3, not included) it runs the published programs too.
