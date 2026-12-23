# RAMTEST: is there room for bigger programs?

Our programs get 30 KB. A GW-BASIC port needs about 440 KB. RAMTEST checks whether 2 MB of RAM on the **XD-N4800** (`8CA00000`-`8CBFFFFF`) is
free to use for that. Why this area: [`Research/BASIC_AND_HOMEBREW_REVIEW.md`](../../Research/BASIC_AND_HOMEBREW_REVIEW.md).

**Status (2026-12-23): `GOOD` on an XD-N4800.** All 2 MB kept its test pattern after RAMTEST was closed, the dictionary was used for a while and RAMTEST was
started again, so the area is usable for bigger programs there. No other model has been tested.

![The result screen when nothing has changed](preview.png)

> **Steps 2 and 3 may freeze the unit.** If that happens, press RESET. If that doesn't help, take the batteries out for a minute. RAMTEST never writes to
> the flash or the SD card, so a restart clears everything it did. Settings changed since the last power-off could be lost.

It refuses to run on any other model.

## Run it

1. Copy `RAMTEST.BIN` to `\HOMEBREW\` on the card and start it from the Homebrew Launcher. Up/down chooses, 訳/決定 (KETTEI on screen) runs.
2. **Step 1, Look.** Reads only. Takes about 15 seconds.
3. **Step 2, Write test.** Press 訳/決定 twice. It tests 4 KB at a time and puts the contents back.
4. **Step 3, Fill it and leave it.** Press 訳/決定 twice. It writes a pattern, then watches it for 2 minutes. The old contents of the 2 MB are lost.
   Wait for the green `STEP 3 OK` line and photograph it.
5. Press 訳/決定 to exit, then start RAMTEST again from the launcher. Photograph the first screen, before pressing anything.
6. If it says `GOOD`, exit, use the dictionary for a few minutes (look words up, play a pronunciation, write on the pad), start RAMTEST again
   and photograph the first screen once more. Don't press RESET or take the batteries out before this.
7. When finished, press RESET so the unit starts clean.

Steps 2 and 3 are locked again each time RAMTEST starts. That is normal: only the pattern in memory carries over, not the menu.

## What the result means

Steps 1 to 3 show whether the memory works and stays put **while a program runs**. A BASIC can't do without that. The screens after a restart show whether
it also survives **between** programs. That is a bonus: without it, BASIC has to be loaded again at each start.

| On screen | Meaning |
|---|---|
| Red `NOT USABLE` in step 1 or 2 | Not usable as it is. The next step stays locked |
| `PARTLY CHANGED` in step 3 | Something uses the memory while programs run. 512 KB or more unchanged is still enough for GW-BASIC |
| Green `STEP 3 OK` | The memory works and nothing touched it for 2 minutes. GW-BASIC looks possible |
| Next start: `GOOD` | It also survives between programs |
| Next start: `PARTLY CHANGED` or `OVERWRITTEN` | The OS or the launcher uses it between programs. BASIC would be loaded again at each start |
| Next start: `NO PATTERN FOUND` | Normal on a first run. After `STEP 3 OK` it means everything was wiped between programs, or the power was lost |
| The unit freezes | Note the step, and in step 2 or 3 where the `>` was |

Letters in the map, 64 KB each: `.` blank, `d` has data (fine), `o` passed, `=` pattern unchanged, `!` changed, `X` failed, `>` being written now.

A good result is strong evidence, not proof: an OS feature you didn't use could still need this memory.

## How it stays safe

- Before the write test it checks that the area isn't a second view of lower memory, which would happen if the unit had only 8 MB.
- Interrupts are off while each 4 KB is swapped out, so the OS never sees the test values.
- It writes back anything the CPU's cache held for the area first, so no OS data is lost.

## Build and test

`./build.sh` needs `gcc-sh-elf` and `binutils-sh-elf`. `tests/run.sh path/to/C468_NOR.BIN` runs fourteen cases in an SH-4 emulator with the unit's own ROM: good
memory, a stuck bit, only 8 MB of RAM, an OS that keeps using the area, cached OS data, the wrong model, and a pattern that comes back whole or damaged. The emulator stops
on any file call, any flash write, and any RAM write outside the 2 MB.
