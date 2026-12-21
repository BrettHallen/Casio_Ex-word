# Casio EX-word
Fiddling with Japanese Casio EX-word electronic dictionaries.<br>

## [libexword](https://github.com/BrettHallen/libexword)
Library that implements low-level OBEX commands to communicate with Casio EX-word dictionaries.<br>

This fork has been updated (Dec 2026) to work on Apple Silicon - tested on Tahoe 26.7.3.<br>

[Brian Johnson's](https://github.com/brijohn) original repo can be found [here](https://github.com/brijohn/libexword).<br>

## [Library Decryptor](/Library_Decryptor)
An open-source/portable version of Casio's ```MDSR2.dll``` library decryptor.

## [Electronic Dictionary Firmware Tools](https://github.com/dictscript/dictscript)
Tools for dumping firmware & loading home brew.  I couldn't get the "transfer NDUMP via USB as an add-in" process to work on my models and so went the OS UPDATE via SD card route.

## [Loading MP3 Files](https://note.com/yumayuma34/n/n98a1e1be0da0?hl=en)
Some information about loading compressed music files.

## Running homebrew on the XD-A4800 (Dataplus 5 / CY104)
Official add-ins bounce on this unit (there is no launcher entry for the homebrew content code `0x700`). The route
that works is to NOR-patch one unused built-in plugin slot with an SD loader, then run programs off the card:

1. **Patch once** — flash **SDLOAD** into the `cj136m` slot (the 類語例解辞典 dictionary); only one 128 KB sector is
   erased, the BIOS/OS/boot are untouched. See [`NOR_Patch/`](/NOR_Patch).
2. **Copy the SD card** — put `NOR_Patch/hbl/sdcard/` on the card root (the **Homebrew Launcher** + programs).
3. **Run** — open 類語例解辞典; the launcher lists the programs (DEMO, SNAKE, KEYVIEW, WHOAMI, NAMESET, RSTNAME).

Full write-up and background: [`NOR_Patch/README.md`](/NOR_Patch) and [`XD-A4800/NOR_findings/`](/XD-A4800/NOR_findings)
(add-in loader RE, the code-execution milestone, the owner-name password finding).

## Patching Username & Passcode
Step-by-step guide: [`Owner_Name/`](/Owner_Name).

These home-brew tools can be used for modifying a device's username & passcode. They run from the Homebrew Launcher
above (they're already on the card in [`NOR_Patch/hbl/sdcard/HOMEBREW/`](/NOR_Patch/hbl/sdcard/HOMEBREW)).
- [**WHOAMI**](/NOR_Patch/sdload/README.md#whoami--show-owner-name--password-read-only): show the current username & passcode (read-only) · [`WHOAMI.BIN`](/NOR_Patch/hbl/sdcard/HOMEBREW/WHOAMI.BIN) · [source](/NOR_Patch/sdload/whoami.c)
- [**NAMESET**](/NOR_Patch/sdload/README.md#nameset--set-the-owner-name-no-keyboard): patch the username, including spaces and lower case. Put the new name on the first line of `OWNER.TXT` on the card root · [`NAMESET.BIN`](/NOR_Patch/hbl/sdcard/HOMEBREW/NAMESET.BIN) · [source](/NOR_Patch/sdload/nameset.c)
- [**RSTNAME**](/NOR_Patch/sdload/README.md#rstname--restore-the-owner-name): undo NAMESET, restoring the `SYSRAM.BAK` backup it made · [`RSTNAME.BIN`](/NOR_Patch/hbl/sdcard/HOMEBREW/RSTNAME.BIN) · [source](/NOR_Patch/sdload/rstname.c)

How it works (where the name lives, why the passcode shows up in RAM): [`XD-A4800/NOR_findings/owner_name.md`](/XD-A4800/NOR_findings/owner_name.md).

## Casio EX-word Models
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

| Model                   | Year   | Code   | OS (PVOS)             | Display | Resolution                         | USB   | Power | Storage       |
|-------------------------|--------|--------|-----------------------|---------|------------------------------------|-------|-------|---------------|
| Dataplus 2 XD-LP4700    | 2005   | L127   | ?                     | B&W     | 480×320 (5.0" FSTN)²               | Mini  | 2xAAA | SD            |
| Dataplus 4 XD-SF4800    | 2009   | L851   | 5.00¹                 | B&W     | 480×320 (5.0")                     | Mini  | 2xAAA | Micro SD      |
| Dataplus 4 XD-SP4850    | 2008   | L831³  | 5.00¹                 | B&W     | 480×320 (5.0")²                    | Mini  | 2xAAA | Micro SD      |
| Dataplus 5 XD-A4800     | 2010   | CY104  | 6.00                  | COL     | 528×320 (5.0" TFT)                 | Micro | 2xAA  | Micro SD      |
| Dataplus 6 XD-B6800     | 2011   | CY163  | 6.00¹                 | COL     | 528×320 + 240×96 colour sub-screen | Micro | 2xAA  | Micro SD      |
| Dataplus 6 XD-D4850     | 2012   | CY425  | 7.00 (+6.00 compat)¹  | COL     | 528×320 + 240×96 colour sub-screen | Micro | 2xAA  | 2 x Micro SD  |
| Dataplus 6 XD-D5900MED  | 2012   | CY419  | 7.00 (+6.00 compat)¹  | COL     | 528×320 + 240×96 colour sub-screen | Micro | 2xAA  | 2 x Micro SD  |
| Dataplus 6 XD-D6100     | 2012   | CY423  | 7.00?¹ ²              | COL     | 528×320 + 240×96 sub-screen²       | Micro | 2xAA  | 2 x Micro SD  |
| Dataplus 7 XD-N4800     | 2013   | CY468  | 7.00?¹ ²              | COL     | 528×320 + 240×96 colour sub-screen | Micro | 2xAA  | 2 x Micro SD  |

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
The XD-SP4850 and XD-D4850 are school-channel variants released mid-year (Aug 2008 / Aug 2012) after their XD-SP4800 / XD-D4800 retail siblings.

## BIOS Version/Test Mode
[1] Hold [ページ▲▲] + [戻る/リスト] + [電源] for 5s when powering on.  This will show the model & BIOS versions.<br>
[2] Now press [▶] [▶] [訳/決定].  There should be two short beeps.<br>
[3] The Test Menu will now appear.

## Casio Software Links
- [EX-word CD Loader](https://support.casio.jp/storage/download_files/003/download/software_download/EX-wordCDLoader0140.EXE)
- [EX-word Library](https://support.casio.jp/storage/download_files/003/download/software_download/EX-wordLibrary0330_0260.EXE)
- [EX-word Text Loader](https://support.casio.com/storage/common/support/download_files/en/003/software/EX-wordTextLoaderIn0310.EXE)
