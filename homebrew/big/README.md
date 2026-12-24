# Big programs: past the 30 KB limit

The Homebrew Launcher gives a program 30 KB. This loader gives it 2 MB: code, data, free memory and a stack of its own. It is the first step
towards GW-BASIC, and any other program can use it too. **XD-N4800 only**, because that is where [`ramtest/`](../ramtest) showed the 2 MB to be free. On any other
model the loader says so and stops.

**Status: confirmed on an XD-N4800 on 2026-12-23.** All 7 checks of BIGTEST passed. [`gwbasic/`](../gwbasic) is built on it.

![BIGTEST after all checks](preview.png)

## Try it: BIGTEST

1. Copy both files from [`card/HOMEBREW/`](card/HOMEBREW) to `\HOMEBREW\` on the card: `BIGTEST.BIN` (the loader) and `BIGTEST.BIG` (the program, 404 KB).
2. Start BIGTEST from the Homebrew Launcher. A bar fills while it loads.
3. It runs seven checks. The last one takes 60 seconds and counts down.
4. Look for the green `ALL 7 CHECKS PASSED` and photograph the screen.
5. Press 訳/決定 (KETTEI). You should be back in the launcher. Start BIGTEST a second time to see that it still works.

**If it freezes,** press RESET, or take the batteries out for a minute if that doesn't help. Note the last thing on the screen: the loading bar, or the number of the check.
Neither file writes to the flash or the card. Settings changed since the last power-off could be lost.

If the loader finds a problem it shows a red line, and 訳/決定 goes back to the launcher. It checks for a missing, incomplete or damaged file.

## Make a big program

A program is two files with the same name: `NAME.BIN`, which is the loader built with that name, and `NAME.BIG`. [`build.sh`](build.sh) shows both for BIGTEST.

- The entry is `int big_main(const struct big_env *env)`. [`big.h`](big.h) has the structure: free memory, stack, the file's own path, and `env->exit(code)`, which leaves from any depth.
- `.bss` is allowed and starts at zero. Ordinary `static` data works.
- Choose the stack size with `--defsym=__big_stack=`. The loader reports it if the program used more.
- Card calls are the same as in small programs (`sdload/sys.S`), and so are the screen and keys (`sdload/lcd.h`).
- Don't write to `74000800`-`74007FFF`. The loader stays there and takes over again at the end.

| Address | What is there |
|---|---|
| `8CA00000` | 64-byte header, then code and data from the file |
| after that | `.bss`, then free memory (`env->heap` to `env->heap_end`) |
| up to `8CC00000` | the stack, growing down |

The OS's interrupts stay on. Its interrupt code uses whichever stack is current (read from the XD-N4800 firmware), and BIGTEST ran
for a minute with its stack in this area without trouble.

## Build and test

`./build.sh` needs `gcc-sh-elf`, `binutils-sh-elf` and `python3`. `tests/run.sh path/to/C468_NOR.BIN` runs thirteen cases in an SH-4 emulator with the unit's own ROM: from the real
launcher into BIGTEST and back, seven kinds of bad file, a missing file, a card that stops, the wrong model, and a program that outgrows its stack. The emulator stops on any
card or flash write, any write to RAM that isn't ours, and any code that runs without the CPU's caches being updated first.
