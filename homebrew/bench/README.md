# BENCH: how fast is this EX-word?

Runs the same short tests on any EX-word that can start our programs, shows the results and adds them as one line to `BENCH.CSV` on the card.
Run it on several units with the same card and the file becomes the comparison table.

**Status (2026-12-24): BENCH 1.1 works on an XD-N4800.** It scored 100 there ([results](../../Benchmarks/BENCH.CSV)). 1.1 adds the scores to BENCH 1.0 and has the same tests.

![The results screen, with emulator numbers](preview.png)

*The numbers in this picture come from the emulator. They are not measurements of an XD-N4800.*

## Run it

1. Copy `BENCH.BIN` to `\HOMEBREW\` on the card. It needs about 300 KB free.
2. Start it from the Homebrew Launcher and leave the keys alone for about half a minute. The screen fills with pale colours and text on the way.
3. Near the end of the screen tests, blue and white stripes appear for a second and a half. Note whether they are clean (see "Fill, no waiting").
4. Photograph the results if you like, then press any key.
5. Move the card to the next unit and repeat. `BENCH.CSV` is in the card's root and opens in any spreadsheet.

**Use the same card everywhere.** The three card results depend on the card as much as on the EX-word. Run it twice on each unit: results that differ by more
than 2 or 3 % mean that something else was running.

## The score

The big number is the overall score: **our XD-N4800 = 100**. A unit with 150 is one and a half times as fast overall, one with 50 half as fast. CPU, memory, screen and SD card each have a
score of their own too, next to their headings.

| Part | Share of the overall score | Results it uses |
|---|---|---|
| CPU | 40 % | Sieve, CRC-32, Multiply + divide |
| Memory | 20 % | RAM read, RAM write, Flash read |
| Screen | 30 % | Fill the screen, Text |
| SD card | 10 % | Write, Read, Small reads |

How it is worked out: each result is divided by the XD-N4800's, and those ratios are averaged, with the shares above as weights. The average is a geometric mean (multiply, then take
the root), so twice as fast in one test and half as fast in an equally important one cancel out, and which unit counts as 100 makes no difference to the order.

- The shares are a judgement, not a measurement: most of our programs wait for the CPU and the screen. The card has the smallest share because it says more about the card than about the EX-word.
- The clock and the copy in cache aren't counted, because they repeat what the CPU tests say. The fill without waiting isn't either, because we don't know yet whether it works on every model.
- A few points' difference means nothing. Run to run, results move by a percent or two.
- The 100 is the first run on 2026-12-23: 230 sieve runs/s, 725 KB/s CRC-32, 625,300 multiply + divide/s, 31.5 / 55.3 / 7.7 MB/s RAM read / RAM write / flash, 22 fills/s, 18,496 characters/s,
  and 1057 / 1993.5 KB/s and 1412.5 small reads/s on the card.
- If a result is missing, its part and the overall score show `-`.

**Files from BENCH 1.0** get their scores the next time BENCH 1.1 adds a line to them. Their results stay as they were.

## What the numbers mean

Higher is better in every row.

| Row | What is measured | How to read it |
|---|---|---|
| Clock, measured | 100,000 additions in a row that each need the previous one, so the CPU does one per clock cycle | **Absolute.** The real CPU speed. Reads about 2 % low (48.2 for 49.2 on the XD-N4800), probably the time the OS takes for its own work |
| set to | What the CPU's clock registers say, worked out with the formula for the SH7305 chip in Casio's calculators | Should agree with the measured clock. If not, trust the measured one |
| Sieve | Finding the primes up to 16384. Small loops with many byte reads and writes | Relative |
| CRC-32 | A checksum, one bit at a time. Shifts and branches | Relative |
| Multiply + divide | Thousands of 32-bit multiply-and-divide pairs | Relative |
| Copy in cache | Copying 4 KB that fits in the CPU's cache | Relative |
| RAM read | Reading 512 KB, much more than the cache holds | **Absolute**, for simple program code. The chip itself can be faster |
| RAM write | Writing 16 KB and pushing it out to the RAM chip | As above |
| Flash read | Reading 512 KB of the firmware from the NOR flash | As above. This is where the OS and its dictionaries' programs run from |
| Fill the screen | One colour over all 528 x 320 pixels, waiting for each pixel to leave as the OS and all our programs do | **Absolute.** Close to the best frame rate a full-screen game can get this way |
| Fill, no waiting | The same without waiting | Only counts if the stripes were clean. Then our programs could draw this fast |
| Text | 8 x 12 characters, drawn with the routine our programs share | Relative |
| Write, 4 KB blocks | A 256 KB file, including closing it | **Absolute** for this card in this unit, OS included |
| Read, 4 KB blocks | The same file, over and over for 2 seconds | As above |
| Small reads, 512 B | Reads from places all over the file, as EXZIM does with its games | As above. A very high number means the OS remembered the data |
| RAM fitted | The size of the RAM chip, found by looking for the address where its contents repeat. Reads only | A good guess. "Could not tell" = no repeat seen |

"Relative" rows are only good for comparing units with each other, and only between equal BENCH versions (the first column of the file). A different compiler or
build setting changes them too, so use the same `BENCH.BIN` on every unit.

If two units have the same clock, the CPU rows should match too. If the CPU rows go up with the clock but the memory or screen rows don't, the memory or the screen is what holds
that model back.

**The OS can switch the CPU between two speeds.** Both firmware dumps we have contain code for it. BENCH measures the speed that programs
get when the launcher starts them: on the XD-N4800 that is the slower one, 49 MHz. If the speed changed during the run, it says so in red.

A `-` means not measured. "Room for a program: 30 KB" is the launcher's limit on every model, not a measurement. The XD-N4800 has 2 MB more that our programs could
use, see [`ramtest/`](../ramtest).

## Extra columns in the file

`frqcr_start`, `frqcr_end`, `pllcr`, `fllfrq` are the raw clock registers, `pvr` and `prr` the CPU's own type numbers. Equal `pvr` and `prr` = the same CPU type.
`bus_set_mhz` is the memory bus clock according to those registers.

## Which models

Nothing in BENCH depends on firmware addresses, so there is no table to fill in per model. The table in `bench.c` only turns the firmware code into a name;
a code it doesn't know shows as "unknown model" and everything still runs. If the unit doesn't identify itself as a `CASIODICS04R` type at all, BENCH leaves its
RAM, flash and clock registers alone and only does the other tests.

| Model | BENCH |
|---|---|
| XD-N4800 | works (1.0 and 1.1) |
| XD-A4800 | **to be tested.** The emulator tests also ran with its firmware image, and the XD-N4800's |
| XD-B6800, XD-D4850, XD-D6100 | **to be tested.** There is no dump of these, and the loader and launcher haven't been confirmed on them either |
| XD-D5900MED | don't run it; that unit stays stock |

## How it stays safe

- It never writes to the flash or the internal storage. In RAM it writes only inside the 30 KB that belong to the program.
- On the card it writes `BENCH.CSV`, and two files it deletes again: `BENCH.TMP` (the speed test) and `BENCH.BAK` (a copy while `BENCH.CSV` is rewritten).
  If the power goes while it is saving, look for the results in `BENCH.BAK`.
- Every test ends after a time. First it checks that the clock chip counts properly, and it gives up if the chip stops.
- An old `BENCH.CSV` is never cut short: if it can't be read, or has grown too big (about 15 KB, some 70 runs), BENCH leaves it alone and says so.

## Build and test

`./build.sh` needs `gcc-sh-elf` and `binutils-sh-elf`. `tests/run.sh` (about a minute) runs `BENCH.BIN` in an SH-4 emulator whose CPU, clock and card speeds are
known and checks the reported numbers against them, at 20 MHz and at 98 MHz. It also tries a missing, full, slow and faulty card, a stopped clock, unknown models, and an
existing results file, and works the scores out a second time to compare. The emulator stops on any flash write, RAM write outside the program, or access to another file. It takes one cycle for every
instruction, so it can't predict real results.
