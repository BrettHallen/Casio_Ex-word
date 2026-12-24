# BBC BASIC on the XD-N4800: can we, and from what?

Research notes, 2026-12-24. No port has been built and nothing here has run on an EX-word. To get past guesswork, the best candidate's interpreter was compiled for our
processor type and run in a general SH-4 emulator (`qemu-sh4eb`, big-endian like ours) with a throwaway stand-in for screen and keys.

## Verdict

**Feasible, and a good fit.** Base it on **R. T. Russell's own BBC BASIC in C** ([BBCSDL](https://github.com/rtrussell/BBCSDL)), with the graphics and sound code of
[PicoBB](https://github.com/Memotech-Bill/PicoBB), its port to the Raspberry Pi Pico. Both have the zlib licence, which allows this.

- **Size of the job: about the same as GW-BASIC with its graphics and sound.** The text stage is somewhat more work, graphics about the same, sound more. This is a judgement, not a measurement.
- **The biggest unknown is mostly answered.** The interpreter is written for little-endian processors and ours is big-endian. 13 changed lines were enough for it to pass the checks below.
- **Memory is no problem.** Programs could have over 1 MB, against about 60 KB in GW-BASIC.
- **One thing to respect: the name.** The licence covers the code, not the name "BBC BASIC". See [Licence](#licence-and-name).

## What the test showed

| Question | Result |
|---|---|
| Does it compile for SH-4? | Yes. The three interpreter files compile without source changes, given two compiler definitions |
| Size | 68 KB for the interpreter, 176 KB with its data, C library and software decimals. GW-BASIC built the same way: 167 KB |
| Does it run big-endian? | Straight away for simple programs. Decimals stored in 5 or 8 bytes, `FOR` with a decimal step and `RETURN` parameters failed, until 13 lines were changed |
| Is it right? | The author's own tests for arrays, 64-bit integers, string slices, parameters by reference and `EXIT` pass. Those for `FOR` and structures pass once the checks that look at single bytes in memory are taken out. Not run: file, conversion and error tests |
| Is it fast enough? | About the same as our GW-BASIC, see below |

Instructions for one turn of a `FOR I%` loop with one statement in it, both interpreters in the same emulator:

| Statement | GW-BASIC | BBC BASIC |
|---|---|---|
| `REM` | 1,307 | 555 |
| `C%=C%+1` | 2,678 | 1,780 |
| `A=B*B` | 2,916 | 2,735 |
| `A=B+1.5` | 2,795 | 5,141 (slow at reading decimal constants) |
| `A=SIN(B)` | 8,416 | 12,362 |
| `A$="AB"+"CD"` | 2,886 | 1,885 |

The loop itself is included in every row. Instruction counts are not times, and neither count includes our screen and key code, so this only shows that the two are in the same class.

**Decimals.** GW-BASIC's core does its own maths in integers. This one uses the compiler's 64-bit decimals, which our build does in software (the processor has no unit for it). That works,
and it is already in the sizes and speeds above.

## Which implementation

| Candidate | Licence | Assessment |
|---|---|---|
| **[BBCSDL](https://github.com/rtrussell/BBCSDL)**, console core | zlib | **Best.** By the author of the Z80 and Windows versions, and active (October 2026). Structures, `CASE`, `WHILE`, 64-bit integers, long strings. The interpreter is cleanly split from the system part |
| **[PicoBB](https://github.com/Memotech-Bill/PicoBB)** | zlib | **Use its parts.** The same interpreter on a small computer without an operating system. It has portable `MODE`/`PLOT`/`VDU` code (18 KB on SH-4) and a BBC sound chip in C. Active (November 2026) |
| [Matrix Brandy](https://github.com/stardot/MatrixBrandy) | GPL 2 or later | Good and very compatible with BBC BASIC V. But 221 KB for the 18 of 24 files that compiled, its graphics are tied to SDL, and our program would become GPL |
| [bbasic](https://github.com/paulgriffiths/bbasic) | GPL 3 | Subset only |
| Z80 version, [Agon port](https://github.com/breakintoprogram/agon-bbc-basic) | zlib | Assembler. Would need a Z80 emulator around it |
| BBC Micro emulator | Varies | The way to run original games with machine code. A separate project, and it needs Acorn's ROMs, which can't go in the repo |

`albanread/BASICV` also turned up in the search, but its page could not be opened, so it isn't judged here.

## How it maps to what we have

### Reused as it is or nearly

- **Big-program loader** (`homebrew/big/`): as it is. The program would be `NAME.BIN` + `NAME.BIG`.
- **Card access** (`hal/ex_card.c`): same calls. `BGET`, `BPUT`, `PTR#` and `EXT#` fit our read and write at a position. It returns GW-BASIC's error numbers, which need translating.
- **Keys, touch pad, clock, scroll-back** (`hal/ex_term.c`): nearly all of it. `TIME` counts 1/100 s and our clock has 1/128 s, which is close enough.
- **Emulator tests** (`gwbasic/tests/`): same method, plus the author's test programs.

GW-BASIC's `hal.h` itself doesn't fit. BBC BASIC expects a different set of about 50 functions (`oswrch`, `osline`, `oskey`, `osopen`, `sound`, ...), so we would write a new
layer with them on top of our existing routines.

### Screen

Everything BBC BASIC draws goes through one stream of `VDU` codes. PicoBB turns that into about 25 simple calls (point, horizontal line, scroll, character), which is what we would write.
Keep the picture in memory and send only what changed, as `hal_picture` does now. That routine only knows pictures 200 lines high with 4 colours, so it needs 256 lines and 16 colours.

| BBC mode | Original | On our 528 x 320 |
|---|---|---|
| 1, 4 | 320 x 256 | 400 x 320 in the right shape, edges blended |
| 2, 5 | 160 x 256 | The same, with wide points |
| 0 | 640 x 256, 80 x 32 text | **The awkward one.** 640 points don't fit. Text in a 6 x 10 font (480 x 320), graphics squeezed |
| 3, 6 | text, 25 lines | Our 80 x 25 text screen |
| 7 | teletext, 40 x 25 | 480 x 300. BBCSDL has a teletext font |

- `MOVE`, `DRAW`, `PLOT`, `CIRCLE`, `ELLIPSE`, `FILL`, `GCOL`, `COLOUR`, windows, user characters: all in PicoBB's code already.
- **New work:** the 25 calls, changing palette colours (`VDU 19`), flashing colours, and speed. A full-screen redraw is limited to about 22 a second.

### Sound

This is the largest new piece. Our driver plays **one** square wave from a list of notes. BBC BASIC needs three tones plus noise, with 16 volumes, all shaped 100 times a second by `ENVELOPE`.

- PicoBB's `sn76489.c` (660 lines) does the mixing, the queues and the envelopes in C. Starting the chip, feeding it and shutting it down stay ours, unchanged.
- **New work:** a mixer in `snd_feed()` in place of the single wave, and a 100-a-second step in our 4 ms timer. It must stay short, because it runs inside an interrupt.

### Keyboard

- `INKEY$`, `GET` and `INKEY(100)`: our key queue covers them.
- **`INKEY(-n)`, "is this key held down?"**, is what games use. We read the key matrix directly, so it is possible. It needs a table from BBC key numbers to ours. Whether several held keys always read correctly
  hasn't been tested.
- **Missing keys.** The usual BBC game keys are Z, X, `*` or `:`, `/`, Return and Space. We have Z, X, Return and Space. The others need stand-ins, for example the arrow keys.
- **Missing symbols:** `~` (hex printing), `|`, `{`, `}`, `[`, `]` and a real backquote. They fit on another pad page. The word page needs BBC words.
- Escape is 戻る, as now.

## Licence and name

- **BBCSDL and PicoBB: zlib.** We may change and publish it, also next to our MIT code. We must keep the notice, mark our version as changed, and not claim to have written it.
- **The name.** The source files say that the name "BBC BASIC" is the property of the British Broadcasting Corporation, used with permission, and "not transferrable to a forked or derived
  work". So our program needs another name, with a line such as "based on R. T. Russell's BBC BASIC". EXZIM instead of ZMACH is the precedent. Working title here: **EXBEEB**.
- **Listings.** The example programs come in the same repository under the same licence. Commercial BBC Micro games and magazine listings don't.
- This is a reading of the texts, not legal advice.

## Risks

| Risk | How bad | What to do |
|---|---|---|
| **More big-endian faults.** Three kinds are fixed, others may hide in files, errors and conversions | Medium | Run all of the author's tests in our emulator, compared with the PC version |
| **Programs that look at memory with `?` and `!`.** `!M%=&12345678` followed by `?M%` gives `&12`, a BBC gives `&78`. Saved `.BBC` files also come out with swapped line numbers | Medium | Decide at the start: keep numbers in memory in BBC order. That means changing the load and store macros and the places that go around them |
| **Assembler and `CALL`.** `[ ... ]` is ARM, x86 or 6502 code | Certain | Leave out. Such listings can't work |
| **BBC Micro games that write to screen memory** at `&3000`-`&7FFF` | Certain | Not supported. Only programs that use BASIC's own commands |
| **Sound mixer too slow** for an interrupt | Low to medium | Count its instructions in the emulator first. Fall back to fewer voices |
| **Pauses.** Empty `FOR` loops run too fast, as in GW-BASIC | Low | Reuse the `hal_pace` idea. `TIME` and `INKEY(n)` pauses are right by themselves |

XD-N4800 only, like GW-BASIC, because of the loader.

## Next to GW-BASIC

| | GW-BASIC | BBC BASIC |
|---|---|---|
| Interpreter changes | 1 line | 13 lines so far, more for BBC number order |
| Our own code | About 950 lines without the font | Estimate 1,200 to 1,500, as well as PicoBB's 3,400 for drawing and sound |
| Loader, card, keys | Had to be built | Exist |
| Maths | Integer code in the core | Software decimals from the library. Works |
| Graphics | One picture format, 4 colours | More modes, 16 colours, drawing code exists |
| Sound | One voice | Four voices with envelopes |
| Reference to test against | Recorded sessions of the original | The PC version of the same source, and its test programs |

## Suggested order

1. **Text:** interpreter with BBC number order, typing and editing, `LOAD`, `SAVE`, `*CAT`, all of the author's tests in our emulator. Then a try on the unit.
2. **Graphics:** modes 1, 2, 4, 5 and 7, then 0.
3. **`INKEY(-n)` and a game.** A good target would be one of the example games in BBCSDL that only uses BASIC's own commands.
4. **Sound:** `SOUND`, then `ENVELOPE`.

## Sources

- [BBCSDL](https://github.com/rtrussell/BBCSDL), commit `88e0126`: `licence.txt`, `README.md`, `src/`
- [PicoBB](https://github.com/Memotech-Bill/PicoBB), commit `07350a9`, and its [description](https://memotech-bill.github.io/PicoBB/)
- [Matrix Brandy](https://github.com/stardot/MatrixBrandy), commit `737d895`
- Our [`gwbasic/`](../homebrew/gwbasic), [`big/`](../homebrew/big), [`sdload/sound.h`](../homebrew/sdload/sound.h) and [BASIC review](BASIC_AND_HOMEBREW_REVIEW.md)
