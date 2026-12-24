# Future directions: community leads

Leads and reference projects suggested by **[TheRainbowPhoenix](https://github.com/TheRainbowPhoenix)**, who knows
the SH7305 / EX-word scene well and wrote many of the EX-word projects listed here (December 2026). Many thanks for
these, and for the earlier pointers on the EX-word's plugin loader. They're organised by theme below.
**Treat everything here as external reference data. We haven't run any of it.** We have read one project so far, NTOS_SH4: see
[section 5](#5-ntos_sh4-what-we-found).

Some of these leads are mainly aimed at the cheaper non-DATAPLUS units (e.g. the E-series), which otherwise have
no known way to run code. Our current route (NOR-patching one built-in plugin slot to load programs from the SD
card, see [`NOR_Patch/`](NOR_Patch) and [`REPRODUCTION_GUIDE.md`](REPRODUCTION_GUIDE.md)) works on the
DATAPLUS 5 XD-A4800. These projects show where to take it next.

## 1. ELF-first launcher (move on from raw `.bin` programs)

Advice: stop loading flat `.bin` shellcode and build programs as proper **ELF files at a fixed address**, using
the CPU's **uTLB** to map them, and calling either the OS's syscalls through a dynamic table or our own syscalls.
Our Homebrew Launcher currently loads flat `SDBOOT`-format images into the 0x74000000 window (max ~30 KB), so this
would be the natural "launcher v4".

| # | Project | What to look at |
|---|---|---|
| 1 | [hollyhock-3](https://github.com/ClasspadDev/hollyhock-3) | ClassPad (SH4) homebrew loader: ELF loading, syscall wrapping |
| 2 | [yal](https://github.com/ClasspadDev/yal) | ClassPad launcher |
| 3 | [Edelweiss](https://github.com/TheRainbowPhoenix/Edelweiss/tree/edelweiss) | EX-word ELF loader / runtime (`edelweiss` branch) |
| 4 | [Exword-Edelweiss-template](https://github.com/TheRainbowPhoenix/Exword-Edelweiss-template) | Starter project for Edelweiss apps |
| 5 | [Exword-toybox](https://github.com/TheRainbowPhoenix/Exword-toybox) | Small EX-word experiments / examples |
| 6 | [NTOS_SH4 (neptune-exword)](https://github.com/TheRainbowPhoenix/NTOS_SH4/tree/neptune-exword) | Alternative OS / runtime for EX-word (`neptune-exword` branch). Reviewed in [section 5](#5-ntos_sh4-what-we-found) |

## 2. Bare-metal toolchain: gint

Advice: **gint is the best option.** It's the bare-metal kernel/library from the Casio graphing-calculator scene,
ported to the EX-word. The SH7305 notes by SimLo and the usual Casio-calculator gotchas apply:
- the display is slow (plan redraws carefully)
- there's no FPU to rely on (use integer / fixed-point maths, as our demos already do)
- file handling has its own rules (cf. our finding that overwriting a file in place doesn't stick, only a freshly
  created one does)
- build with **GCC 15, not GCC 12** (we currently use Ubuntu's `gcc-sh-elf` 13.2)

Reportedly **USB is easy once gint runs**.

| # | Project | What to look at |
|---|---|---|
| 7 | [gint-exword](https://github.com/TheRainbowPhoenix/gint-exword/tree/exword) | gint port for EX-word (`exword` branch) |

## 3. Audio

Advice: sound means driving the SoC's SPU/FSI and codec directly, which is a long, ongoing community effort. A
shortcut: **copy audio files straight into internal memory** (over USB, or with an explorer tool such as EXPLR) in
the device's own `SOUND` format and let the built-in player handle them, sidestepping DCC. A sample of that format
is in [`Research/Sound_Sample/`](Research/Sound_Sample).

| # | Project | What to look at |
|---|---|---|
| 8 | [DCC-SuperH](https://github.com/TheRainbowPhoenix/DCC-SuperH) | Direct codec/audio work on SuperH |
| 9 | [libexword-re (cd-content-mode)](https://github.com/TheRainbowPhoenix/libexword-re/tree/cd-content-mode) | libexword fork exploring the USB handshake issue (`cd-content-mode` branch); relevant to our libexword fork |

## 4. Overclocking and ports

Projects to borrow from once code runs comfortably: CPU clock tuning, and big ports already done on SH4
calculators (ClassPad / fx-CG).

| # | Project | What to look at |
|---|---|---|
| 10 | [Xtune-exword (EXTune)](https://github.com/TheRainbowPhoenix/Xtune-exword/tree/exword) | Overclocking tool for EX-word (`exword` branch) |
| 11 | [cgdoom-cg100](https://github.com/cheparukhin/cgdoom-cg100) | DOOM port for Casio fx-CG100 |
| 12 | [CPDoom](https://github.com/ClasspadDev/CPDoom) | DOOM port for ClassPad |
| 13 | [wince-classpad](https://github.com/KaraRyougi/wince-classpad) | Windows CE on the ClassPad |
| 14 | [gpsp-sh4-jit](https://github.com/KaraRyougi/gpsp-sh4-jit/tree/main) | GBA emulator with an SH4 JIT |

## 5. NTOS_SH4: what we found

Reviewed 2026-12-24, by reading the code and comparing it with our two NOR dumps. Nothing was run. Lead and code by
[TheRainbowPhoenix](https://github.com/TheRainbowPhoenix).

[NTOS_SH4](https://github.com/TheRainbowPhoenix/NTOS_SH4) loads Windows-style programs (PE `.EXE`/`.DLL`, big-endian SH-4) from an add-in.
The page that opens first (`main`) is the ClassPad fx-CP400 version. The EX-word work is in two other branches:

| Branch | What it is | Hardware status, by its own documents |
|---|---|---|
| [`exword`](https://github.com/TheRainbowPhoenix/NTOS_SH4/tree/exword) (read at `0be9353`) | Loader that keeps the Casio OS running | Ran `CALC.EXE` on a real XD-A8500 |
| [`neptune-exword`](https://github.com/TheRainbowPhoenix/NTOS_SH4/tree/neptune-exword) (read at `623285f`) | Neptune, a small OS that takes over the machine and hands it back on exit | README says nothing has run on real hardware; its notes mention a black screen on an XD-D6600 |

**What helps us**

1. **Big programs don't need the uTLB.** The `exword` loader puts programs straight into ordinary RAM (`0x8Cxxxxxx`), as our
   [`homebrew/big/`](homebrew/big) does. What it adds is relocation: the program file lists its own addresses, so it can load wherever a model
   has free RAM. See `exword/pe_runner.cpp` and `src/pe_rebase.hpp`.
2. **The XD-A4800 looks like an XD-A8500 inside.** All three of the project's XD-A8500 ROM fingerprints match our C104 dump at the same
   addresses. None match C468 at those addresses.
3. **The XD-A4800 may have only 8 MB of RAM.** The project lists 8 MB for the XD-A8500. If the XD-A4800 is the same, `0x8CA00000`, which our big
   programs use on the XD-N4800, would be a second view of `0x8C200000`. The project tries `0x8C300000`-`0x8C5FFFFF` instead. Our scan of C104 finds
   about 50 references into that range, so it needs a RAM test first. `BENCH` reports the RAM size.
4. **Main-screen touch position, for the XD-A4800.** `hal/sh/io.c` (`neptune-exword`) reads x and y over I2C (address `0x90`, commands `0xC4` and
   `0xD4`, pen contact on port `0xA4050134` bit 0, calibration at `0x8C000054`). The C104 touch code uses the same commands, port and calibration
   address. We did not find those commands in the C468 touch code, so the XD-N4800 probably has a different touch chip. The driver has not run on hardware.
5. **Faster drawing.** It sends pixels without a `SYNCO` after each one, and says that is how its EX-word key tester draws. `BENCH` measured 57 full
   screens a second that way on the XD-N4800, against 22 with the wait.
6. **A C compiler that runs on the unit** (`sh4cc/`, about 900 KB). It should fit our 2 MB area, but has only run in emulation.

**Memory map, confirmed in our dumps.** The OS routine that translates addresses is at `0x80035F5A` (C104), with a matching one in C468.
`0x70000000` is the program window and `0x74000000` the RAM window. The project's notes say the first is read-only.

**Cautions**

- Don't start Neptune on the XD-N4800 yet. On a ROM it doesn't know it falls back to the XD-A8500 layout, which uses `0x8C700000`. The C468 firmware
  refers to that megabyte about 1,300 times. Neptune does check that the area is empty first.
- **Licence:** Unlicense (public domain), with exceptions. `THIRD-PARTY.md` in `neptune-exword` lists Microsoft fonts and Borland samples that may not be
  redistributed, and some CC BY-SA fonts. `main` also holds material taken from Windows apps. Copy single source files, not whole folders.

**Suggested next step:** run `BENCH` on the XD-A4800 to settle the RAM size, then add relocation to the big-program loader so that one
file can serve both models.

## How these fit with what we have

- Our SDLOAD + launcher already gives a working entry point on the XD-A4800. An ELF loader (section 1) or gint
  (section 2) could run **from that same entry point** with no further flashing. That's probably the cheapest first
  experiment.
- gint/hollyhock assume an SH7305-class SoC. Our unit is SH-4A, and the keyboard, LCD and SD details we measured
  (KEYVIEW, `lcd.h`, the BIOS SD routines) are the per-model pieces a port would need.
- For units with no code execution at all (E-series), these projects are the starting point; our NOR-patch route
  needs the Test Menu OS UPDATE loader, which those units may not have.
