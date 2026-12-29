# Homebrew for the EX-word

Everything needed to run our own programs from an SD card: the loader add-in, the Homebrew Launcher, the programs and
their source. Setup steps are in the [main README](../README.md#running-homebrew-sdldr--homebrew-launcher).

| Folder | What it is |
|---|---|
| [`SDLDR/`](SDLDR) | The add-in you install over USB (`dict install SDLDR`). It starts `SDBOOT.BIN` from the SD card |
| [`hbl/`](hbl) | Homebrew Launcher, which lists the programs on the card and runs the one you pick. With a key map from KEYMAP, pressing a letter jumps to the first program starting with it (confirmed on the XD-N4800). **[`hbl/sdcard/`](hbl/sdcard) is the ready-made SD card**: copy its contents to the card root |
| [`ndump/`](ndump) | NDUMP, an add-in that copies the unit's firmware flash to a file, with a progress display. Works on the XD-N4800 (32 MB in 29 seconds) |
| [`sdload/`](sdload) | Source of the SD loader used by SDLDR, plus the owner-name tools (WHOAMI, NAMESET, RSTNAME) and the code that programs share: screen, small touch panel, dimming and sound |
| [`sdload/demos/`](sdload/demos) | DEMO, SNAKE, KEYVIEW, SCREEN and SUBSCR |
| [`explr/`](explr) | EXPLR and EXPLRCP, the file explorer |
| [`keymap/`](keymap) | KEYMAP, which records where each key is and saves a key map other programs can read. GW-BASIC, EXZIM and the launcher's letter jump use it. Works on the XD-N4800 |
| [`exzim/`](exzim) | EXZIM, which plays Zork I-III and seven other free text adventures. Works on the XD-N4800. Not on the ready-made card; see its README |
| [`bench/`](bench) | BENCH, which measures the CPU, memory, screen and card speed, gives an overall score and adds the results to `BENCH.CSV` on the card, for comparing models. It runs on the XD-N4800 ([results](../Benchmarks/BENCH.CSV)); other models are still to be tested |
| [`ramtest/`](ramtest) | RAMTEST, which checks whether the XD-N4800 has 2 MB of RAM free for bigger programs such as a BASIC. On an XD-N4800 all 2 MB passed. **It may freeze the unit until RESET**; see its README |
| [`big/`](big) | Loader for programs up to 2 MB instead of 30 KB, with BIGTEST to try it. XD-N4800 only. BIGTEST passed on an XD-N4800 |
| [`gwbasic/`](gwbasic) | GW-BASIC: type, run, save and load BASIC programs, with graphics, sound, and symbols on the touch pad. Needs a key map from KEYMAP. XD-N4800 only, and it works there, sound included |
| [`forth/`](forth) | Forth (pForth): type words, write programs in an editor on the unit, save and load them. Needs a key map from KEYMAP. XD-N4800 only; emulator-only so far |
| [`rpn15/`](rpn15) | RPN15, a programmable RPN calculator with a mode modelled on the HP-15C and one on the HP-16C, which runs published programs for both (`.15c` and `.16c` files). Needs a key map from KEYMAP. XD-N4800 only; runs on the unit; the 16C mode and touch on the main screen are emulator-only so far |
| [`sound/`](sound) | SNDTEST, which plays beeps and a tune to test the sound code in [`sdload/sound.h`](sdload/sound.h). XD-N4800 only, and it passed there |

LEVEL9, which plays Level 9's text adventures with their pictures, is in a repository of its own:
[`EX-word/` in our fork of the Level 9 interpreter](https://github.com/BrettHallen/Level9/tree/master/EX-word). Works on the XD-N4800. It is built with
the shared code here (`big/`, `sdload/`, `keymap/` and `explr/`) and tested with GW-BASIC's emulator, so check it too when those change.

The ready-made card has the programs from `sdload/`, `sdload/demos/` (except SCREEN) and `explr/`. The others have to be copied over; the
[main README](../README.md#more-programs) lists what to copy.

The other way to start the launcher is to patch a built-in dictionary in the firmware flash. That is in
[`NOR_Patch/`](../NOR_Patch), and it uses the same loader and the same card.

## Screen colours
Every program draws dark text on a white background, because the EX-word's screen is very reflective and a black background
is hard to film. The colours are in [`sdload/colors.h`](sdload/colors.h). To change them, edit that file, copy it to `hbl/`,
`explr/` and `exzim/`, and rebuild. DEMO's plasma scene is the one exception, as it fills the screen with colour.

## Screen dimming and the touch pad
The OS dims the screen after 60 seconds because it never sees the keys our programs read. [`sdload/oswake.h`](sdload/oswake.h)
has the calls that brighten it again, and one that reads the touch pad, for the XD-A4800 and XD-N4800.
[`sdload/maintouch.h`](sdload/maintouch.h) reads where the main screen is touched (XD-N4800, emulator only so far; RPN15 uses it).

## The small screen on the XD-B, XD-D and XD-N
[`sdload/subscr.h`](sdload/subscr.h) draws on the 240 x 96 colour touch panel above the keyboard and reads where it is touched. The
`SUBSCR` demo in [`sdload/demos/`](sdload/demos) uses it. The details are in
[`XD-N4800/NOR_findings/sub_screen.md`](../XD-N4800/NOR_findings/sub_screen.md).

| Model | Small screen support |
|---|---|
| XD-N4800 | first version confirmed on the unit; the current one is emulator-only so far |
| XD-B6800, XD-D4850, XD-D6100 | emulator-only, on images of sister models. **Each needs a test on the real unit** |
| XD-D5900MED | expected to work like the other XD-D models, but **don't test on it**: it stays stock |
| XD-A4800 | has no such panel; the code switches itself off |
