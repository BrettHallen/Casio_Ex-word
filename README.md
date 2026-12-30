# Casio EX-word
Fiddling with Japanese Casio EX-word electronic dictionaries.<br>

## Running homebrew (SDLDR + Homebrew Launcher)
**SDLDR** is a small add-in that you install over USB like any add-on dictionary. Opening it starts our **Homebrew
Launcher** (HBL) from the SD card, which lists the programs on the card and runs the one you pick. Nothing in the
firmware is changed, and adding a program is just copying a file to the card. The loader, launcher, programs and their
source are all in [`homebrew/`](/homebrew).

> **Tested on two models only so far:** the **XD-N4800** (Dataplus 7, CY468), using SDLDR as described here, and the
> **XD-A4800** (Dataplus 5, CY104), where the same launcher and programs run through the older
> [firmware patch](#alternative-firmware-patch-xd-a4800). SDLDR itself hasn't been confirmed on the XD-A4800 yet.
> Other models are untested.

### What you need
- [`exword` from my libexword fork](https://github.com/BrettHallen/libexword), built from the current source. Builds from
  before 22 Dec 2026 corrupt add-ins on 64-bit machines, and the add-in then drops straight back to the Library.
- The SDLDR add-in: [`homebrew/SDLDR/`](/homebrew/SDLDR)
- A FAT32 SD card with the launcher files: [`homebrew/hbl/sdcard/`](/homebrew/hbl/sdcard)

### Install and run
1. **Prepare the card.** Copy the *contents* of `homebrew/hbl/sdcard/` to the card root, so that `SDBOOT.BIN` and the
   `HOMEBREW` folder are at the top level. Put the card in the dictionary (slot 1 on the XD-N4800).
2. **Connect over USB.** On the dictionary open ライブラリー (Library) → パソコン接続 (PC connection), plug in the cable
   and press 訳/決定 (Enter). There are [step-by-step pictures](/XD-D4850/USB_Connection_Steps.md) from the XD-D4850.
3. **Install SDLDR.** Start `exword` from the folder that contains `SDLDR`:
   ```
   cd homebrew
   exword
   connect
   dict auth <username>
   dict install SDLDR
   exit
   ```
   If this computer has never been paired with the dictionary, run `dict reset <username>` once instead of `dict auth`.
   **`dict reset` deletes every add-on already installed on the dictionary.**
4. **Run it.** In the Library, open **SD Loader (Homebrew Launcher)**. Cursor up/down chooses a program, 訳/決定 runs it,
   and the program returns to the list when it exits. "[ Back to menu ]" leaves the launcher.

With a longer list, page up/down moves a page and **pressing a letter jumps to the first program starting with it**, so G
goes to GWBASIC. The letters need the key map that [KEYMAP](#more-programs) saves on the card; the other keys work without
it. The letter jump is confirmed on the XD-N4800.

If the unit freezes, press RESET. To uninstall, connect again, run `dict auth <username>`, then `dict remove SDLDR`.

### Programs included
These are in [`homebrew/hbl/sdcard/HOMEBREW/`](/homebrew/hbl/sdcard/HOMEBREW). Not every program has been checked on both models.

| Program | What it does | Writes to |
|---|---|---|
| [`DEMO`](/homebrew/sdload/demos) | Graphics demo: plasma, bouncing balls, starfield | nothing |
| [`SNAKE`](/homebrew/sdload/demos) | Snake, steered with the cursor keys | nothing |
| [`KEYVIEW`](/homebrew/sdload/demos) | Shows key codes as you press keys (hold 訳/決定 for 3 s to exit) | nothing |
| [`SUBSCR`](/homebrew/sdload/demos) | Test card and sketch pad on the small touch panel above the keyboard (XD-N4800; XD-B and XD-D support is new and [not yet run on a real unit](/XD-N4800/NOR_findings/sub_screen.md#which-models)) | nothing |
| [`EXPLR`](/homebrew/explr) | File explorer with hex, text and picture viewers | nothing |
| [`EXPLRCP`](/homebrew/explr) | EXPLR plus copying a file to the SD card | SD card |
| [`WHOAMI`](/homebrew/sdload/README.md#whoami--show-owner-name--password-read-only) | Shows the owner name and passcode (XD-A4800 and XD-N4800) | nothing |
| [`NAMESET`](/homebrew/sdload/README.md#nameset--set-the-owner-name-no-keyboard) | Sets the owner name from `OWNER.TXT` (XD-A4800; XD-N4800 support is new and not yet run on a real unit) | **internal memory**, SD card backup |
| [`RSTNAME`](/homebrew/sdload/README.md#rstname--restore-the-owner-name) | Undoes NAMESET from its backup (same models as NAMESET) | **internal memory** |

The three owner-name tools refuse to run on any other model, because the addresses they use are per-model.

### More programs
These aren't on the ready-made card yet, so copy them over yourself. Each program's own README has the steps.

| Program | What it does | Copy to the card | Status | Writes to |
|---|---|---|---|---|
| [`KEYMAP`](/homebrew/keymap) | Asks you to press each key once and saves a key map that other programs read. **Run it first**: GW-BASIC, EXZIM, LEVEL9 and the launcher's letter jump need it. Run it again if the card moves to another model | `KEYMAP.BIN` to `HOMEBREW` | Works on the XD-N4800 | `HOMEBREW/KEYMAP.DAT` |
| [`GWBASIC`](/homebrew/gwbasic) | Microsoft's GW-BASIC: type, run, save and load programs, with full-screen graphics, sound, and symbols on the small touch panel. Example programs included | contents of [`gwbasic/card/`](/homebrew/gwbasic/card) | Works on the XD-N4800, including graphics and sound. XD-N4800 only | `BASIC` folder |
| [`FORTH`](/homebrew/forth) | A standard Forth (pForth) with an editor, so you can write, save and run programs on the unit. Text only so far. Example programs included | contents of [`forth/card/`](/homebrew/forth/card) | Works in the emulator; not yet run on a unit. XD-N4800 only | `FORTH` folder |
| [`RPN15`](/homebrew/rpn15) | A programmable RPN calculator that switches between a scientific mode modelled on the HP-15C and a bits-and-bytes mode modelled on the HP-16C. It runs published programs for both (`.15c` and `.16c` files), and the touch panel has the 40 keys of the one in use. Thirteen example programs included, among them Moon Lander and a subnet calculator | contents of [`rpn15/card/`](/homebrew/rpn15/card) | Runs on an XD-N4800; the 16C mode and touch on the main screen only in the emulator so far. XD-N4800 only | `RPN15` folder |
| [`EXZIM`](/homebrew/exzim) | Plays Zork I-III and [seven other free text adventures](/homebrew/exzim/GAMES.md) | contents of [`exzim/sdcard/`](/homebrew/exzim/sdcard) (includes KEYMAP) | Works on the XD-N4800 | saved games in `GAMES` |
| [`LEVEL9`](https://github.com/BrettHallen/Level9/tree/master/EX-word) | Plays Level 9's text adventures with their pictures, among them Lords of Time, Snowball, Knight Orc and Red Moon. It lives in [our fork of the Level 9 interpreter](https://github.com/BrettHallen/Level9). The games are not included; its README says [where to get them](https://github.com/BrettHallen/Level9/tree/master/EX-word#2-the-games) | made by its [`makecard.py`](https://github.com/BrettHallen/Level9/tree/master/EX-word#3-copy-them-across) script: the program, a folder for each game, and the pictures | Works on the XD-N4800. XD-N4800 only | `LEVEL9` folder |
| [`BENCH`](/homebrew/bench) | Measures CPU, memory, screen and card speed and gives an overall score, to compare models (our XD-N4800 = 100) | `BENCH.BIN` to `HOMEBREW` | Works on the XD-N4800 ([results](/Benchmarks/BENCH.CSV)); other models to be tested | `BENCH.CSV` |
| [`SNDTEST`](/homebrew/sound) | Plays beeps and a short tune to test the sound code | contents of [`sound/card/`](/homebrew/sound/card) | Works on the XD-N4800. XD-N4800 only | nothing |
| [`RAMTEST`](/homebrew/ramtest) | Checks that 2 MB of RAM is free for bigger programs. **It may freeze the unit until RESET** | `RAMTEST.BIN` to `HOMEBREW` | Passed on the XD-N4800. XD-N4800 only | nothing (RAM only) |
| [`BIGTEST`](/homebrew/big) | Tests the big-program loader, below | contents of [`big/card/`](/homebrew/big/card) | Passed on the XD-N4800. XD-N4800 only | nothing |

### Writing your own
Put a `<NAME>.BIN` in `HOMEBREW` on the card and it shows up in the launcher. The format is in the
[launcher README](/homebrew/hbl/README.md), and [`homebrew/`](/homebrew) lists the shared code for the screen, keys, small
touch panel and sound.

The launcher gives a program 30 KB. On the XD-N4800, the [**big-program loader**](/homebrew/big) raises that to 2 MB for
code, data and stack. A big program is two files, `<NAME>.BIN` (the loader) and `<NAME>.BIG` (the program). GW-BASIC is
built on it.

### Alternative: firmware patch (XD-A4800)
Before SDLDR worked, we started the launcher by patching one built-in dictionary slot (`cj136m`, 類語例解辞典) with the same
SD loader. It still works, but it **writes to the firmware flash**, so try SDLDR first. Steps, safety notes and undo are in
[`NOR_Patch/`](/NOR_Patch), and the background is in [`XD-A4800/NOR_findings/`](/XD-A4800/NOR_findings).

## [libexword](https://github.com/BrettHallen/libexword)
Library that implements low-level OBEX commands to communicate with Casio EX-word dictionaries.<br>

This fork has been updated (Dec 2026) to work on Apple Silicon - tested on Tahoe 26.7.3.<br>

[Brian Johnson's](https://github.com/brijohn) original repo can be found [here](https://github.com/brijohn/libexword).<br>

## [Library Decryptor](/Library_Decryptor)
An open-source/portable version of Casio's ```MDSR2.dll``` library decryptor.

## [Electronic Dictionary Firmware Tools](https://github.com/dictscript/dictscript)
Tools for dumping firmware & loading home brew.  The "transfer NDUMP via USB as an add-in" process now works on my XD-N4800 with the fixed libexword. Before that fix I used the OS UPDATE via SD card route ([`NOR_Dumper/`](/NOR_Dumper)). A version of NDUMP that shows its progress on the screen is in [`homebrew/ndump/`](/homebrew/ndump); it works on the XD-N4800 (32 MB in 29 seconds).

## [Loading MP3 Files](https://note.com/yumayuma34/n/n98a1e1be0da0?hl=en)
Some information about loading compressed music files.

## Patching Username & Passcode
Step-by-step guide: [`Owner_Name/`](/Owner_Name).

These home-brew tools can be used for modifying a device's username & passcode. They run from the Homebrew Launcher
above (they're already on the card in [`homebrew/hbl/sdcard/HOMEBREW/`](/homebrew/hbl/sdcard/HOMEBREW)).
- [**WHOAMI**](/homebrew/sdload/README.md#whoami--show-owner-name--password-read-only): show the current username & passcode (read-only) · [`WHOAMI.BIN`](/homebrew/hbl/sdcard/HOMEBREW/WHOAMI.BIN) · [source](/homebrew/sdload/whoami.c)
- [**NAMESET**](/homebrew/sdload/README.md#nameset--set-the-owner-name-no-keyboard): patch the username, including spaces and lower case. Put the new name on the first line of `OWNER.TXT` on the card root · [`NAMESET.BIN`](/homebrew/hbl/sdcard/HOMEBREW/NAMESET.BIN) · [source](/homebrew/sdload/nameset.c)
- [**RSTNAME**](/homebrew/sdload/README.md#rstname--restore-the-owner-name): undo NAMESET, restoring the name from the backups it made (`FUNCSET.BAK` / `SYSRAM.BAK`) · [`RSTNAME.BIN`](/homebrew/hbl/sdcard/HOMEBREW/RSTNAME.BIN) · [source](/homebrew/sdload/rstname.c)

How it works (where the name lives, why the passcode shows up in RAM): [`XD-A4800/NOR_findings/owner_name.md`](/XD-A4800/NOR_findings/owner_name.md).

## Casio EX-word Models
What the letters and numbers in a model name mean: [`MODEL_NUMBERING.md`](/MODEL_NUMBERING.md).

These are the models that I currently have:
- [Dataplus 2 XD-LP4700](/XD-LP4700)
- [Dataplus 4 XD-SF4800](/XD-SF4800)
- [Dataplus 4 XD-SP4850](/XD-SP4850)
- [Dataplus 5 XD-A4800](/XD-A4800)
- [Dataplus 6 XD-B6800](/XD-B6800)
- [Dataplus 6 XD-D4850](/XD-D4850)
- [Dataplus 6 XD-D5900MED](/XD-D5900MED)
- [Dataplus 6 XD-D6100](/XD-D6100)
- [Dataplus 7 XD-N4800](/XD-N4800)
- XD-20
- XD-400
- XD-80A
- XD-E15

| Model                   | Year   | Code   | OS (PVOS)             | Display | Resolution                         | USB   | Power | Internal Storage | External Storage |
|-------------------------|--------|--------|-----------------------|---------|------------------------------------|-------|-------|------------------|------------------|
| Dataplus 2 XD-LP4700    | 2005   | L127   | ?                     | B&W     | 480×320 (5.0" FSTN)²               | Mini  | 2xAAA |                  | SD               |
| Dataplus 4 XD-SF4800    | 2009   | L851   | 5.00¹                 | B&W     | 480×320 (5.0")                     | Mini  | 2xAAA |                  | Micro SD         |
| Dataplus 4 XD-SP4850    | 2008   | L831³  | 5.00¹                 | B&W     | 480×320 (5.0")²                    | Mini  | 2xAAA |                  | Micro SD         |
| Dataplus 5 XD-A4800     | 2010   | CY104  | 6.00                  | COL     | 528×320 (5.0" TFT)                 | Micro | 2xAA  |                  | Micro SD         |
| Dataplus 6 XD-B6800     | 2011   | CY163  | 6.00¹                 | COL     | 528×320 + 240×96 colour sub-screen | Micro | 2xAA  |                  | Micro SD         |
| Dataplus 6 XD-D4850     | 2012   | CY425  | 7.00 (+6.00 compat)¹  | COL     | 528×320 + 240×96 colour sub-screen | Micro | 2xAA  |                  | 2 x Micro SD     |
| Dataplus 6 XD-D5900MED  | 2012   | CY419  | 7.00 (+6.00 compat)¹  | COL     | 528×320 + 240×96 colour sub-screen | Micro | 2xAA  |                  | 2 x Micro SD     |
| Dataplus 6 XD-D6100     | 2012   | CY423  | 7.00?¹ ²              | COL     | 528×320 + 240×96 sub-screen²       | Micro | 2xAA  |                  | 2 x Micro SD     |
| Dataplus 7 XD-N4800     | 2013   | CY468  | 7.00?¹ ²              | COL     | 528×320 + 240×96 colour sub-screen | Micro | 2xAA  |                  | 2 x Micro SD     |

Display, resolution and power are from Casio's official spec pages (arch.casio.jp) unless marked.
Main screens are 5.0" panels under a 5.3" touch panel; DP6/DP7 sub-screens are 2.6" colour touch panels.
The XD-A4800 PVOS is read from my own NOR dump (`CASIOPVOS600` boot-area signature).

¹ PVOS from the `CASIOPVOSnnn` boot-area signature in [dictdump](https://github.com/dictdump/dictdump) reference dumps of
  the same hardware family, not yet from these units: L823/L850 (DP4) = 5.00; CY102–127, CY167, CY197 (DP5/DP6 XD-A/XD-B)
  = 6.00; CY405/410/413/436 (XD-D generation) accept both 6.00 and 7.00 images. Confirm by dumping each unit.<br>
² Not on Casio's spec archive; inferred from the sibling model (XD-LP4600 for the LP4700, XD-SF4800 for the SP4850,
  XD-D/XD-N generation for the D6100 and N4800).<br>
³ The [`XD-SP4850`](/XD-SP4850) BIOS screen reads `L831` (and libexword reports `Sub: gy831`).<br>
⁴ Not in Casio's January/February 2012 XD-D launch line-up; year inferred from the XD-D generation (2012, replaced by XD-N in 2013).

Years are Japanese retail release years from launch press coverage (PC Watch, ケータイ Watch, BCN) and kakaku.com listings.
The XD-SP4850 and XD-D4850 are mid-year updates (Aug 2008 / Aug 2012) of the XD-SP4800 / XD-D4800.

## BIOS Version/Test Mode
[1] Hold [ページ▲▲] + [戻る/リスト] + [電源] for 5s when powering on.  This will show the model & BIOS versions.<br>
[2] Now press [▶] [▶] [訳/決定].  There should be two short beeps.<br>
[3] The Test Menu will now appear.

## Casio Software Links
- [EX-word CD Loader](https://support.casio.jp/storage/download_files/003/download/software_download/EX-wordCDLoader0140.EXE)
- [EX-word Library](https://support.casio.jp/storage/download_files/003/download/software_download/EX-wordLibrary0330_0260.EXE)
- [EX-word Text Loader](https://support.casio.com/storage/common/support/download_files/en/003/software/EX-wordTextLoaderIn0310.EXE)
