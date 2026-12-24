# Casio BASIC on the EX-word, and the hidden calculator engine

Research notes, 2026-12-24. The leads and the source this builds on come from **[TheRainbowPhoenix](https://github.com/TheRainbowPhoenix)**. No program has been
built for the EX-word, and nothing here has run on a real unit. The ROM's own maths code was run in our SH-4 emulator, on both NOR dumps (XD-N4800 C468, XD-A4800 C104).

## Verdict

1. **The scientific engine is there, and homebrew should be able to call it.** Both ROMs hold a 91-entry table of decimal maths routines, reached through a pointer the OS
   keeps at `0xFD800320`. The numbers are the same on both models. The built-in calculator uses five of them (+, −, ×, ÷ and one more, number 15, which is √).
2. **In the emulator it gives right answers**, to 15 digits, for arithmetic, roots, powers, logs, trig and hyperbolics. What is left is a test on a real unit.
3. **The hardware part (FAS) is smaller than it sounds.** It adds or subtracts 8 decimal digits at a time. The prize is the library of finished functions, not raw speed.
4. **Good news for the HP-15C-style calculator:** 15 digits and exponents to ±999 cover the 15C's 10 digits and ±99, with no maths library of our own to write.
5. **Casio BASIC is feasible. Best route: our own interpreter for a well-chosen subset**, on top of this engine. The ZIP is an excellent reference, but it has no licence and contains tables and
   fonts taken from Casio's ROM, so it can't go in our repo as it is.

## 1. What is in the ZIP

`cbasic-rt.zip`: 59 files, about 13,000 lines of C, a Linux program (`rt_run`) and two example programs. We read it and did not compile or run any of it.

It is a rebuild of the **ClassPad fx-CP400's** BASIC, worked out from Casio's ROM and from the ClassPad Manager software for Mac.

| Part | Files | Use to us |
|---|---|---|
| Decimal number format and functions | `ccas_obcd.*`, `ccas_obcd_fn.*` | **High, as documentation.** Explains the format and names the ROM routines |
| Program flow (`If`, `For`, `While`, `Switch`, `Goto`) | `cb_ctrl.c`, `cb_inter.c` | High as a reference for exact behaviour |
| Commands, graphics, lists, strings, matrices, statistics | `cb_rt.c` (3,031 lines), `*.inc` | High as a reference |
| Text to internal code | `cb_cbc.c`, `cb_im.c` | Medium. ClassPad's own codes |
| Reader for ClassPad program files (`.xcp`), pictures (`.c2p`) | `cb_xcp.c`, `cb_c2p.c` | Medium, only for ClassPad programs |
| Algebra system | `ccas_cas.c`, `ccas_alg.inc` | Low |
| Font and keyword tables | `cb_romfont.c`, `cb_im_tab.h`, `cb_cbc_tab.h` | **Don't reuse.** Casio's data |

**Licence: none.** There is no licence file and no licence text in the source. We can read it but not copy it without the author's permission. Even with permission, the parts copied or closely
translated from Casio's software would stay a problem.

**Two limits worth knowing**

- The interpreter's own numbers are fixed point with 8 decimals, not Casio's decimal format. It converts only for functions such as `sin`. So `1E-10` is lost, and numbers stop at about 9.2E10.
  A port would have to change that all the way through.
- It draws on a 312 x 425 portrait screen. Ours is 528 x 320 landscape.

The source mentions tests and tools (`tests/obcd_rom_check.py`, `tools/sh4i`) that are not in the ZIP.

## 2. The maths engine in the EX-word ROM

### Is it the calculators' code?

Yes, as far as we can tell. The best evidence is a mistake they share. The ZIP says the fx-CP400 ROM works with 200/π as `63.66197723675799729016`, which is wrong from the 14th digit (the true
value is 63.66197723675**813**...). The same wrong constant is in both EX-word ROMs (C468 at `0x8002F3BC`). The table of 24 logarithm constants the ZIP describes is there too.

### The hardware unit

| Address | Size | Meaning |
|---|---|---|
| `0xA4CB0014` | 32 bits | First number, 8 decimal digits |
| `0xA4CB0018` | 32 bits | Second number |
| `0xA4CB0010` | 16 bits | Write a command, read the status (bit 12 = carry) |
| `0xA4CB001C` | 32 bits | Result |

Commands: `1` add, `0` subtract, `+2` include the previous carry, `+4` always include a carry. The ROM reads the result straight after the command, without waiting. Long numbers are done in 8-digit pieces.

- Each ROM has 34 groups of references to these registers, all inside the maths library. No other `0xA4CB00xx` register is used.
- The register list comes from [SimLo's notes](https://media.taricorp.net/prizm/simon_chm/fxCG20_Registers.htm), which call it the "BCD ALU", with
  [the commands described](https://media.taricorp.net/prizm/simon_chm/fx_legacy_customized.htm) for older chips at another address. Our ROM code works with that description.
- The [page TheRainbowPhoenix linked](https://bible.planet-casio.com/simlo/chm/v20/fx_7305_Registers.htm) confirms the same four addresses for our chip family (SH7305) under "Cmod", as `FASCR`, `FASSRA`,
  `FASSRB` and `FASDR` ("BCD Calculation"). It lists no other decimal registers, and nothing about multiplying or dividing.
- **Cmod2A** (`0xA4CD0000`-`0xA4CD0050`) is on the same page: it draws characters into screen memory, with masks and a copy unit. Both ROMs hold a few references to its addresses. We didn't look into it, since
  TheRainbowPhoenix says it is slow and of little use today.

### Calling it

```c
typedef struct { unsigned char b[12]; } obcd;      /* must be 4-byte aligned */
/* r0 = routine number, r4 = a (also receives the result), r5 = b or angle mode */
/* jump to *(unsigned *)0xFD800320 */
```

This is the same scheme as our file calls (`sys.S`), with another pointer. The return value is 0, or an error number such as `0x11` for √−1. The boot code at `0x80036120` (C468) sets the pointer, and
the calculator at `0x8033FCDA` (C468) calls through it.

| No. | Function | No. | Function |
|---|---|---|---|
| 0, 1, 2, 3 | a+b, a−b, a×b, a÷b | 30, 31, 32 | sinh, cosh, tanh |
| 4 | a to the power b | 33, 34, 35 | asinh, acosh, atanh |
| 5 | compare: 1 equal, 2 less, 4 greater | 36 | absolute value |
| 15 | √a | 37, 38, 39 | whole part, fraction, round down |
| 16, 17 | eˣ, 10ˣ | 40, 41, 42 | −a, a², 1/a |
| 18, 19 | ln, log | 43 | factorial |
| 23, 24, 25 | sin, cos, tan | 64 | make a small whole number (0-10); from reading only |
| 26, 27, 28 | asin, acos, atan | 29 | angle of the point x=a, y=b, with the mode in r6; tried once |

Angle mode for 23-28: 0 = degrees, 1 = radians, 2 = gradians.

About 45 more entries are not worked out yet. They include logic, whole-number remainder and conversions. We haven't found number-to-text and text-to-number.

### What the emulator showed

200 random inputs per function and ROM, compared with a 40-digit calculation. The hardware unit is our model, written from the notes above.

| Function | Result, both ROMs | Instructions, about |
|---|---|---|
| + − × ÷ | All correctly rounded to 15 digits | 500 to 3,300 |
| √ | 92% correctly rounded, the rest about 1 off in the 15th digit | 4,900 |
| Powers, eˣ, 10ˣ, ln, log | All correctly rounded (one log input on C104 gave no number, most likely log 0; not looked into) | 17,000 to 37,000 |
| sin, cos, tan in **degrees**; asin, acos, atan in all three modes | All correctly rounded | 20,000 to 37,000 |
| sinh, cosh, tanh and inverses | All correctly rounded (atanh only fails at ±1, where it should) | 25,000 to 28,000 |
| sin, cos, tan in **radians** | Small error from the wrong constant: sin 10 is right to 13 digits | 30,000 to 40,000 |
| sin, cos, tan in **gradians** | **Wrong in our run** (sin gave 0). Our emulator or our way of calling may be at fault. Until then: multiply by 0.9 and use degrees |  |

At the 48 MHz `BENCH` measured, 37,000 instructions take at least 0.8 ms and a division at least 0.07 ms. Real times will be longer. That is plenty for a calculator, and fine for BASIC.

### Risks

| Risk | How bad | What to do |
|---|---|---|
| The unit is switched off, or behaves differently, outside the built-in calculator | Low to medium | Test on hardware first. We saw no code that switches it on |
| The library keeps working values at fixed RAM addresses (`0x8C007328`-`0x8C007378`) | Low | Never call it from an interrupt, for example the sound code |
| Another model has another table | Low | Before use, check the code behind the pointer and that 2+3 gives 5. Fall back to our own code |

## 3. The number format (OBCD)

12 bytes, most significant first. One decimal digit per half byte.

| Bytes | Content |
|---|---|
| 0-7 | A zero, then 15 digits, with the decimal point after the first digit |
| 8-9 | Extra digits, used in constants. Results have zeros here |
| 10-11 | Exponent + 1000 as four decimal digits, + 5000 if the number is negative |

| Number | Bytes |
|---|---|
| 1 | `01 00 00 00 00 00 00 00 00 00 10 00` |
| 0.3 | `03 00 00 00 00 00 00 00 00 00 09 99` |
| −512 | `05 12 00 00 00 00 00 00 00 00 60 02` |
| 3628800 | `03 62 88 00 00 00 00 00 00 00 10 06` |

The first half byte marks special values: `4` infinity, `8` undefined (such as 1÷0), `9` and `A` false and true, `F` error with its number in byte 11. In the emulator 0.1 + 0.2 gives exactly 0.3.

It is not whole-number arithmetic: it is decimal floating point, which is why results look like a pocket calculator's. The older fx-9860G saves numbers
[in another layout](https://cahute.org/topics/number-formats.html), so its files would need converting.

Reading, printing and rounding numbers is easy to write ourselves, a few hundred lines.

## 4. The HP-15C-style calculator

- **It fits.** Work in 15 digits, round to 10 after each step, and limit exponents to ±99 ourselves.
- **How close to a real 15C?** + − × ÷ should match, apart from rare double-rounding cases. For logs and trig our last digit will be the correctly rounded one, and the
  15C's isn't always. Programs that depend on the 15C's own last-digit errors would differ. Exact copies need the HP's own routines.
- **Radians:** the wrong constant only shows from about the 13th digit for ordinary angles. Harmless in a 10-digit display unless the angle is large or the result is close to zero.
- **Size:** without its own maths code it has a good chance of fitting in the 30 KB of a normal program. Then it could also run on the XD-A4800, where the big-program loader doesn't.
- `SOLVE`, integrals, matrices and complex numbers still have to be written.

## 5. Which Casio BASIC?

There are several languages with that name. The choice matters more than anything else in this document.

| | fx-9860G / fx-CG family | ClassPad (the ZIP) |
|---|---|---|
| Style | One-letter variables, `?→A`, `Lbl`, `Locate`, `Getkey` | Named variables, functions, algebra |
| Screen | Small landscape, fits ours well | Portrait, touch |
| Source to learn from | [C.Basic](https://github.com/0v0katai/C.Basic) (page could not be opened today, licence not checked) | The ZIP |
| Fit with our engine | Good | Needs an algebra system for full use |

**Recommendation: the fx-9860G / fx-CG dialect.** We expect far more small programs and games to exist for it. That is a judgement, not a count.

| Route | What you get | Effort, next to our yardsticks | Verdict |
|---|---|---|---|
| **A. Own interpreter, subset** | Typing in and running common listings: variables, `If`, `For`, `While`, `Goto`, lists, strings, `Locate`, `Getkey`, simple graphs | About 3,000 to 4,000 lines of new C. **More than GW-BASIC or BBC BASIC**, where the interpreter existed | **Best** |
| B. Port the ZIP | ClassPad programs | Fastest to a first demo, then the number system and screen need redoing. Blocked by licence | Only with permission, and not published with Casio's tables |
| C. Faithful copy | Any calculator program file unchanged | Several times A: exact key codes, spacing, matrices, statistics, equation layout, file import | Not now |

What we can reuse for A: big-program loader, card access, keys, touch pad, clock, scroll-back and sound from GW-BASIC, and the emulator test method. The clever part, the maths, comes from the ROM.

What stays different: the calculators' screen is 128 x 64 points (fx-9860G) or 384 x 216 (fx-CG), so pictures need scaling. `Getkey` numbers need a table from our keys to Casio's. Symbols such as `→` and `⇒` need
places on the touch pad. "Casio BASIC" is Casio's name, so the program should have its own.

**Is it worth it?** GW-BASIC already runs, and BBC BASIC would be less work and a stronger language. The reason to do Casio BASIC is charm: a Casio running Casio programs on Casio's own hidden engine.

## Suggested order

1. **CALCTEST**, a small program for a real unit. It checks the pointer, runs each function against known answers, tries the hardware unit directly, and measures times. It only uses RAM and writes nothing to flash.
   One try on the XD-N4800 and one on the XD-A4800 settles whether section 2 holds on real units.
2. If it passes: a small shared header (`sdload/obcd.h`) with the calls and number printing.
3. **The RPN calculator**, which gains the most for the least work.
4. Casio BASIC, route A. Ask TheRainbowPhoenix about a licence for the ZIP in the meantime.

## Sources

- `cbasic-rt.zip` from TheRainbowPhoenix (files dated 2026-12-09), read only
- `XD-N4800/NOR/C468_NOR.BIN`, `XD-A4800/NOR/C104_NOR.BIN`
- SimLo's documentation: [SH7305 registers](https://bible.planet-casio.com/simlo/chm/v20/fx_7305_Registers.htm), read directly; [older register list](https://media.taricorp.net/prizm/simon_chm/fxCG20_Registers.htm) and [older chips](https://media.taricorp.net/prizm/simon_chm/fx_legacy_customized.htm), read through an automatic summary
- [Cahute: number formats](https://cahute.org/topics/number-formats.html)

### Addresses

| | C468 (XD-N4800) | C104 (XD-A4800) |
|---|---|---|
| Table of routines | `0x80164648`, 91 entries | `0x80136C84`, 91 entries |
| Jump code behind `0xFD800320` | `0x80024820` | `0x80024820` |
| Low-level routines | from about `0x8002B19C` | about `0x78` lower |
