# Homebrew for the EX-word

Everything needed to run our own programs from an SD card: the loader add-in, the Homebrew Launcher, the programs and
their source. Setup steps are in the [main README](../README.md#running-homebrew-sdldr--homebrew-launcher).

| Folder | What it is |
|---|---|
| [`SDLDR/`](SDLDR) | The add-in you install over USB (`dict install SDLDR`). It starts `SDBOOT.BIN` from the SD card |
| [`hbl/`](hbl) | Homebrew Launcher. **[`hbl/sdcard/`](hbl/sdcard) is the ready-made SD card**: copy its contents to the card root |
| [`sdload/`](sdload) | Source of the SD loader used by SDLDR, plus the owner-name tools (WHOAMI, NAMESET, RSTNAME) |
| [`sdload/demos/`](sdload/demos) | DEMO, SNAKE, KEYVIEW, SCREEN and SUBSCR |
| [`explr/`](explr) | EXPLR and EXPLRCP, the file explorer |
| [`keymap/`](keymap) | KEYMAP, which records where each key is and saves a key map other programs can read. Runs on the XD-N4800 |
| [`exzim/`](exzim) | EXZIM, which plays Zork I-III and seven other free text adventures. Not run on an EX-word yet, so it isn't on the ready-made card; see its README |
| [`bench/`](bench) | BENCH, which measures the CPU, memory, screen and card speed and gives an overall score and adds the results to `BENCH.CSV` on the card, for comparing models. Version 1.0 ran on the XD-N4800; 1.1, with the score, is still to be tested, so it isn't on the ready-made card |
| [`ramtest/`](ramtest) | RAMTEST, which checks whether the XD-N4800 has 2 MB of RAM free for bigger programs such as a BASIC. On an XD-N4800 all 2 MB passed. **It may freeze the unit until RESET**; see its README |
| [`big/`](big) | Loader for programs up to 2 MB instead of 30 KB, with BIGTEST to try it. XD-N4800 only. BIGTEST passed on an XD-N4800 |
| [`gwbasic/`](gwbasic) | GW-BASIC: type, run, save and load BASIC programs, with graphics and with symbols on the touch pad. XD-N4800 only, and it runs there; its sound is new and still to be tested on the unit |
| [`sound/`](sound) | SNDTEST, which plays beeps and a tune to test the sound code in [`sdload/sound.h`](sdload/sound.h). XD-N4800 only, and it passed there |

The other way to start the launcher is to patch a built-in dictionary in the firmware flash. That is in
[`NOR_Patch/`](../NOR_Patch), and it uses the same loader and the same card.

## Screen colours
Every program draws dark text on a white background, because the EX-word's screen is very reflective and a black background
is hard to film. The colours are in [`sdload/colors.h`](sdload/colors.h). To change them, edit that file, copy it to `hbl/`,
`explr/` and `exzim/`, and rebuild. DEMO's plasma scene is the one exception, as it fills the screen with colour.

## Screen dimming and the touch pad
The OS dims the screen after 60 seconds because it never sees the keys our programs read. [`sdload/oswake.h`](sdload/oswake.h)
has the calls that brighten it again, and one that reads the touch pad, for the XD-A4800 and XD-N4800.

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
