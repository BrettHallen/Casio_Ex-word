# BASIC on the EX-word, and a review of existing homebrew

Research notes, 2026-12-23. Apart from the RAM test, nothing here has been built for or run on an EX-word by us. Licences and dates are as found in each
repository that day. "No licence" means no licence file was found, so its code can be read but not copied without asking.

## Short answer

- **Yes, a BASIC interpreter is practical.** The processor is far faster than the machines BASIC was written for, and we already have the
  screen, keyboard and SD file access it needs.
- **Don't port MSX-BASIC itself.** It is Z80 code tied to the MSX video and sound chips, and we found no licensed release of its source.
- **Port GW-BASIC instead.** It is MSX-BASIC's close Microsoft relative, with the same style of editor and much the same `LINE`, `CIRCLE`, `PAINT`,
  `DRAW` and `PLAY`. Microsoft published it under the MIT licence, and a portable C version now exists.
- **One thing decides it: memory.** That version needs about 440 KB and our programs get 30 KB. Other people's homebrew uses megabytes of RAM
  outside that window, but the usual address looks risky on the XD-N4800. A small RAM test came first, and **2 MB at `0x8CA00000` passed on an XD-N4800** (2026-12-23).
- **If the RAM had failed the test**, the fallback was to write a small integer BASIC that fits in 30 KB, the way EXZIM does.
- **Biggest finding in the review:** someone has sound working on an XD-A4800, with published source (18 December 2026). See part 1.

---

# Part 1: existing homebrew

## Most relevant to us

| Project | What it is | Licence | State | Use to us |
|---|---|---|---|---|
| [exword-audio-sample](https://github.com/jisho-maniac/exword-audio-sample) | Plays a tune from homebrew, without dimming | GPL-2.0 | Author reports it working on **XD-A4800**; codec start-up also on XD-N4700 | **High.** Solves sound, which we had down as far off |
| [blprobe-exword](https://github.com/jisho-maniac/blprobe-exword) | Finds why the screen dims, and reads the lid switch | GPL-2.0 | Verified by its author on XD-A4800 | **High.** A dimming fix that needs no per-model OS address |
| [Edelweiss](https://github.com/TheRainbowPhoenix/Edelweiss) | Loads large ELF programs from an add-in | No licence | Experimental. Knows the XD-A8500 and XD-D6600 firmware only | **High** as a reference for RAM use. Its notes on unsafe RAM are essential reading |
| [exword-ram-scanner](https://github.com/ToTo-40417/exword-ram-scanner) | Tests RAM block by block, restoring it after | GPL-2.0 | 8 MB passed on an XD-N6500 (DATAPLUS 7) | **High.** The test we need, on a close relative of the XD-N4800 |
| [gnuboy-ex](https://github.com/brijohn/gnuboy-ex) | Game Boy emulator | GPL-2.0 | Finished; last change 2018. Works on DATAPLUS 5-7 | Medium. Proves that a big C program with a 3-8 MB pool runs |
| [exword-template](https://github.com/brain-hackers/exword-template) | Starter project for add-ins, with a small C library | GPL-2.0 | Active (Nov 2026) | Medium. Standard starting point in Japan |
| [gint-exword](https://github.com/TheRainbowPhoenix/gint-exword/tree/exword) | Port of the gint calculator kernel | README allows any use; no licence file | Active (Dec 2026) | Medium. Good drivers, but too large for the 30 KB window |
| [edelweiss-mquickjs](https://github.com/TheRainbowPhoenix/edelweiss-mquickjs) | **JavaScript interpreter** with drawing, keys and touch | Port has no licence; engine is MIT | Basic scripts confirmed on hardware; graphics not | **High** as a model for BASIC: same kind of program |
| [exword-memo-app](https://github.com/hiroki147/exword-memo-app) | Text editor with romaji-to-kana input | GPL-2.0 | Active (Oct 2026) | Medium. Text entry ideas |

We found **no BASIC interpreter for the EX-word**. The nearest things are the JavaScript port above and
[C.Basic](https://github.com/0v0katai/C.Basic), a Casio BASIC for the graphing calculators, which is a different language.

## Everything else, by type

**Launchers, shells and file managers**

| Project | Notes |
|---|---|
| [EXplorer](https://github.com/brain-hackers/EXplorer) | File manager, GPL-2.0, Sept 2026 |
| [EXWord-Explorer](https://github.com/TheRainbowPhoenix/EXWord-Explorer) | The original EXPLR. Dec 2026, still no licence. Now has USB file transfer |
| [Exword-toybox](https://github.com/TheRainbowPhoenix/Exword-toybox) | Unix-style shell with small editors, on Edelweiss |
| [FakeTerminal](https://github.com/yukkuri-Dev/FakeTerminal) | Terminal base, GPL-2.0. Described as Lua-powered, but its `src/lua` is an external link and wasn't checked |
| [yal](https://github.com/ClasspadDev/yal), [hollyhock-3](https://github.com/ClasspadDev/hollyhock-3) | ClassPad launchers. Useful for ELF loading ideas, not directly usable |

**Whole operating systems**

| Project | Notes |
|---|---|
| [exword-dp6-linux](https://github.com/hiroki147/exword-dp6-linux) | Linux 6.18 with X, touch and sound on an XD-D4800 (DATAPLUS 6). GPL-2.0. Source of the sound start-up sequence |
| [exword-dp10-linux](https://github.com/kuroma6666/exword-dp10-linux) | Linux on two DATAPLUS 10 models, plus an add-in loader for them |
| [NTOS_SH4](https://github.com/TheRainbowPhoenix/NTOS_SH4/tree/neptune-exword) | NT-like toy OS. Its README says nothing in it has run on real hardware |

**Games, media and demos:** [badapplex](https://github.com/yukkuri-Dev/badapplex) (video player, overclocks beyond the rated limit),
[tinyking-exword](https://github.com/TheRainbowPhoenix/tinyking-exword) (game, hardware behaviour unconfirmed),
[oekaki](https://github.com/hiroki147/oekaki) (touch drawing), [exllm-exword](https://github.com/ToTo-40417/exllm-exword) (a small Japanese language model, run
on an XD-B4800 and XD-N6500). [doom-for-exword](https://github.com/yukkuri-Dev/doom-for-exword) is only the starter template so far.
[exword-jvm](https://github.com/TheRainbowPhoenix/exword-jvm) is currently an exit-key test, not a Java machine.

**Measuring and dumping:** [exword-hardware-dump](https://github.com/ToTo-40417/exword-hardware-dump) (clock speeds),
[RRDMP](https://github.com/TheRainbowPhoenix/RRDMP) (ROM and 16 MB RAM dumper), [oswatch](https://github.com/hiroki147/oswatch) (touch state),
[Xtune-exword](https://github.com/TheRainbowPhoenix/Xtune-exword/tree/exword) (overclocking, MIT, experimental),
[exword-screen-capture](https://github.com/ToTo-40417/exword-screen-capture) (records the screen over USB, MIT; see below).

**Emulators**

| Project | Notes |
|---|---|
| [casio-cg50](https://github.com/hexbinoct/casio-cg50) | Boots the fx-CG50 calculator's own OS. Same processor family, MIT, very active. The best base if we ever want a full EX-word emulator |
| [RuK](https://github.com/TheRainbowPhoenix/RuK) | SH4 emulator in Python, MIT, for learning rather than speed |
| [EXeSX](https://github.com/TheRainbowPhoenix/EXeSX) | For the later **ARM** EX-words. Not our hardware |
| ExQlem | Named in our notes, but the repository couldn't be opened and isn't in its author's public list. Possibly private or renamed |

Our own test emulator (`homebrew/exzim/tests/emu_z.c`) remains the most practical tool for our programs.

**Older foundations:** [libdataplus](https://github.com/brijohn/libdataplus), [libexword](https://github.com/brijohn/libexword) and
[dictscript](https://github.com/dictscript/dictscript). Nothing newer replaces what we took from them.

## Who is active

- **TheRainbowPhoenix**: the most prolific, mostly large experimental work. Many of the repositories have no licence.
- **jisho-maniac, hiroki147, ToTo-40417, kuroma6666, yukkuri-Dev**: Japanese developers, mostly GPL-2.0, publishing real hardware results since mid-2026.
- **brain-hackers**: hosts the starter template and EXplorer. Most of its other work is for the Sharp Brain.
- **brijohn**: wrote the original tools. The EX-word repositories have been quiet since 2018-2024.

## What we should take from this

1. **Sound.** The audio codec is off while homebrew runs. Two port bits power it, then it is set up over I2C and fed samples directly.
   Update `FUTURE_DIRECTIONS.md`, which calls sound a long effort. The code is GPL-2.0.
2. **Dimming.** `blprobe` masks one interrupt (`IMR10` bit 1) instead of calling OS functions, so it could cover models `oswake.h` doesn't know.
   The catch, by its own account: closing the lid no longer turns the screen off, and auto power-off probably stops too, until it is unmasked.
3. **Filming.** `exword-screen-capture` records the display over USB on models with projector support. That is confirmed on an XD-N6500, so the
   XD-N4800 is a candidate. It would avoid the reflective-screen problem in the videos.
4. **Larger programs.** See the next part.

A naming point: these projects call the chip an SH7724, while our notes say SH7305. The audio and interrupt registers matched the SH7724 manual on their
units. We haven't settled which name is right.

---

# Part 2: a BASIC interpreter

## (a) Does it fit our constraints?

| Need | What we have | Verdict |
|---|---|---|
| Speed | 24 MHz measured on a DATAPLUS 6 and 32 MHz on a DATAPLUS 7 ([source](https://github.com/ToTo-40417/exword-hardware-dump/blob/main/docs/TESTED_HARDWARE.md)), 32-bit | Fine. An MSX runs at 3.58 MHz, 8-bit |
| Decimals | No floating-point unit | Fine. Software maths, as in the original BASICs |
| Screen | 528 x 320 colour | Fine. 65 columns with our font; 80 needs one 6 pixels wide |
| Save and load | Create, read, write, seek, list and delete on SD | Fine. Delete and re-create the file on every save |
| Letters and digits | KEYMAP: A-Z, and Shift + Q-P for digits | Fine |
| **Symbols** | Only `. , ? " ' -` so far, in EXZIM | **Needs work.** BASIC also needs `= + * / ( ) < > : ; $ % # ^` |
| **Memory** | 30 KB for program and data together | **The real limit** |

**Symbols.** On the XD-N4800, put a symbol pad on the small touch panel with `subscr.h`, which already works on hardware. On the
XD-A4800, use the 記号 key plus a letter, with a chart on screen.

### The memory question

Homebrew from the Japanese scene uses a fixed RAM area outside the 30 KB window. The common code
([memmgr.c](https://github.com/brain-hackers/exword-template/blob/main/src/libc/memmgr.c)) picks it by model number:

| Model number | Area | Size | Our units |
|---|---|---|---|
| below 160 | from `0x8C4BE400` | 3 MB | XD-A4800 (104) |
| 160 and up | from `0x8C800000` | 8 MB | XD-N4800 (468) |

This is an assumption that has worked in practice. The OS does not hand this memory out. Edelweiss
[stopped using](https://github.com/TheRainbowPhoenix/Edelweiss/blob/edelweiss/docs/MEMORY-BACKEND.md) a different area after finding that
the XD-A8500's firmware writes to it.

So we searched our two dumps for instructions that load an address in that range:

| Range | XD-A4800 (C104) | XD-N4800 (C468) |
|---|---|---|
| `0x8C400000`-`0x8C7FFFFF` | 51 loads, the last clear one at `0x8C6CB444` | about 2,500 loads |
| `0x8C800000`-`0x8C9FFFFF` | 6 loads | **730 loads, up to at least `0x8C94BD70`** |
| `0x8CA00000`-`0x8CBFFFFF` | 2, both look like text | 2, both look like text |
| `0x8CC00000`-`0x8CFFFFFF` | 8, mostly `0x8CC20000` and `0x8CE30000` | 9, mostly the same addresses |

- On the XD-N4800, the usual area **starts on memory the firmware also uses**. It may be harmless if that code is idle while an add-in runs. We don't know.
- **`0x8CA00000`-`0x8CBFFFFF` (2 MB) looks unused on both units** and is the best candidate.
- This only finds fixed addresses. Memory reached through calculated pointers would not show up, so it needs a test on the hardware.
- That the XD-A4800 has RAM at this address is also unconfirmed. Others report 16 MB on related models, which would cover it.

## (b) MSX-BASIC or something else?

**MSX-BASIC is the wrong thing to port.**

- **It is hardware.** It lives in a [32 KB ROM](https://konamiman.github.io/MSX2-Technical-Handbook/md/Chapter1.html) with the MSX BIOS, in Z80 code. It
  drives the TMS9918 video chip, which has 16 KB of its own memory, and the AY-3-8910 sound chip. `SPRITE$`, `VPOKE`, `VDP()`, `SOUND` and
  `ON SPRITE` are those chips.
- **It isn't free.** Microsoft has released [GW-BASIC](https://github.com/microsoft/GW-BASIC) and [6502 BASIC](https://github.com/microsoft/BASIC-M6502) under
  MIT. We found no such release of MSX-BASIC. The free MSX BIOS, [C-BIOS](https://cbios.sourceforge.net), has no BASIC.
- **We found no ready-made clone.** The one "MSX-like" interpreter that turned up, [defini7/BASIC](https://github.com/defini7/BASIC), is C++20 with no licence.

There are two honest ways to get the MSX feel:

1. **GW-BASIC plus MSX extras.** Port GW-BASIC, then add `SPRITE$`, `PUT SPRITE`, `SOUND` and `VPOKE` in software. Many simple MSX listings would then run
   with few or no changes. Programs with machine code or direct chip access would not.
2. **An MSX emulator** with a ROM from an MSX you own. That gives real MSX-BASIC and games. Gnuboy EX shows that this class of emulator runs
   here. It is a separate, larger project, needs the same extra RAM, and the ROM could never go in the repo.

## (c) Candidates

Code sizes are from compiling for our processor type (`-m4a-nofpu`, big-endian, optimised for size). That is a size check only: none of these were run.

| Candidate | Licence | Size on SH-4 | Fits 30 KB? | Assessment |
|---|---|---|---|---|
| **[gw-basic-win64](https://github.com/adocarreno/gw-basic-win64)** (core only) | MIT | 89 KB code, 10 KB data, 341 KB working memory | No | **Best choice.** See below |
| [BASIC-M6502-CPORT](https://github.com/garyexplains/BASIC-M6502-CPORT) | MIT | 107 KB with C library, 112 KB memory | No | Microsoft 6502 BASIC in C. No graphics or screen editor |
| [MY-BASIC](https://github.com/paladin-t/my_basic) | MIT | 258 KB before the C library | No | Well kept, but a modern dialect rather than a retro one |
| [slviajero/tinybasic](https://github.com/slviajero/tinybasic) | BSD-3 | Not measured, needs adapting to compile | Unlikely | Feature-rich and made for small boards; about 11,000 lines |
| [BBC BASIC](https://github.com/rtrussell/BBCSDL) | zlib | Not measured | No | Excellent language, but far from MSX |
| [uBASIC](https://github.com/adamdunkels/ubasic) | BSD-3 | 3 KB | Yes | A teaching example: no editor, very few commands |
| [TOYOSHIKI Tiny BASIC](https://github.com/vintagechips/ttbasic_lin) | GPL (version not stated) | 6.4 KB | Yes | Proven, Japanese, integers only. Would make our program GPL |
| [TinyBasicPlus](https://github.com/BleuLlama/TinyBasicPlus) | Unclear: marked MIT, but based on code allowed for "personal use only" | Not measured | Probably | Avoid because of the licence |
| **Our own small BASIC** | Ours | Estimated 12-16 KB, going by EXZIM (12.2 KB) | Yes | **Fallback** |

**Why gw-basic-win64.** It is a C rewrite of Microsoft's published 1983 source, and its structure suits us well:

- All hardware access is behind one 71-line header, [`hal.h`](https://github.com/adocarreno/gw-basic-win64/blob/main/src/hal/hal.h). The core has no Windows code.
- **Every core file compiled for SH-4 without changes.** Apart from that header, it needs about a dozen standard C functions.
- Decimals use Microsoft's own format in integer code, so the missing floating-point unit doesn't matter.
- Memory is read and written a byte at a time where we looked, which should suit our big-endian processor.
- The repo includes recorded sessions we can replay in our emulator to check a port.

**Risks.** It is very new (last change 22 December 2026) with one author and no track record. Its test results are the author's claim. We haven't run its test
suite, but it does run DONKEY.BAS on a PC (see [the target](#target-donkeybas)).

## (d) What a first version would do

**Version 1: text only**
- Type numbered lines, `LIST`, edit lines on screen, `RUN`, `NEW`, and stop with 戻る
- `PRINT`, `INPUT`, `INKEY$`, `IF`, `FOR`, `GOSUB`, `DATA`, arrays, strings and decimals, all as the core provides
- `SAVE`, `LOAD` and `FILES` in `\BASIC\` on the card, as plain text so listings can be written on a PC
- Symbol entry, plus shortcuts for common keywords

**Version 2: graphics.** The core's 320 x 200 mode fits the screen as it is; its 640 x 200 mode does not. MSX-style sprites and 256 x 192 would come after.

**Version 3: sound.** `BEEP`, `SOUND` and `PLAY`, using the audio findings in part 1.

**Fallback in 30 KB:** whole numbers only, variables A-Z, one array, simple strings, `PRINT`, `INPUT`, `IF`, `FOR`, `GOSUB`, `RND`, `SAVE`, `LOAD`, and `PSET`/`LINE` drawn
straight to the screen. Programs could be up to roughly 10 KB.

## Recommended path

| Step | What | Size | Touches flash? |
|---|---|---|---|
| 1 | **RAM test program** for `0x8CA00000`-`0x8CBFFFFF`: check that the RAM exists, save it, write patterns, restore, log to SD. Then leave a pattern there, use the unit, and see whether the OS changes it. **Done: [`homebrew/ramtest/`](../homebrew/ramtest), passed on an XD-N4800** | Small | No |
| 2 | **Big-program loader**: a small SDBOOT program that loads a larger one from SD into that RAM. **Done: [`homebrew/big/`](../homebrew/big), passed on an XD-N4800** | Small to medium | No |
| 3 | **GW-BASIC, text only**, tested in our emulator with the recorded sessions first. **Built: [`homebrew/gwbasic/`](../homebrew/gwbasic), runs on an XD-N4800** | Medium to large | No |
| 4 | **Graphics, with `SOUND` keeping time but silent.** Done when DONKEY.BAS is playable on the unit. **Built, full screen, runs on an XD-N4800** | Medium | No |
| 5 | Real sound: DONKEY.BAS with its sound effects. **Built, with [`homebrew/sound/`](../homebrew/sound) to test it. The sound test passed on an XD-N4800; GW-BASIC with sound has only run in the emulator** | Medium | No |
| 6 | MSX extras | Medium | No |

### Target: DONKEY.BAS

Brett's target (2026-12-23) is that GW-BASIC runs [DONKEY.BAS](https://github.com/coding-horror/donkey.bas), the 1981 IBM PC game. It lands in **step 4**.

- **The port already runs it on a PC.** We built the core on Linux with a stand-in for the screen and keys. The unmodified game showed its title, drew the road, moved the
  car and donkey, changed lanes on Space and played the crash. This says nothing yet about the EX-word build or its speed.
- **Step 3 (text)** should show the title screen. The game then needs `SCREEN 1`, `DRAW`, `PAINT`, `GET` and `PUT`, which are step 4.
- **`SOUND` sets the speed.** The game loop has no delay of its own: it waits on `SOUND 20000,1`, a tone almost nobody can hear, about 18 times a second. So step 4
  needs `SOUND` and `PLAY` to take the right time even while they are silent. The two message pauses are empty `FOR` loops, so they need a speed setting.
- **Keys:** only Space and Esc. 戻る can be Esc.
- **Screen:** its 320 x 200 picture fits the 528 x 320 screen at normal size with a border.
- **Copyright:** the listing is marked IBM 1981 and we found no licence, so it shouldn't go in the repo. Copy your own to `\BASIC\` on the card.

Start on the **XD-N4800**: it has the symbol pad and an unpatched way in. The XD-A4800 should follow, but run the RAM test there too, because a program started from the
patched dictionary slot may find memory in a different state.

Steps 1 and 2 are worth doing even without BASIC. They would remove the 30 KB limit for every program, including EXZIM, which is nearly full.

**Risk in step 1:** writing to RAM can freeze the unit or lose unsaved settings. It doesn't touch flash, and removing the batteries should clear it.

## Not certain

- Whether the 2 MB area is ever used by the OS. On the XD-N4800 it kept a test pattern through normal dictionary use, but a feature
  that wasn't used could still need it. The XD-A4800 is untested
- How complete or correct gw-basic-win64 is away from Windows
- All results in part 1 are their authors' reports. We have tried none of them
- DATAPLUS 8 support is unknown; Gnuboy EX is [reported](https://wiki3.jp/brain/name/Gnuboy_EX) not to work on DATAPLUS 4 and earlier, or 9 and later
- Smaller or private projects, and anything shared only on Discord or Japanese wikis, may be missing
