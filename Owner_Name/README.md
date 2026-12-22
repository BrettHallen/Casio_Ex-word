# Owner name tools (XD-A4800, XD-N4800)

Three small homebrew programs for the owner name ("ユーザー名") shown on the メニュー screen and the power-off
screen, plus the 4-digit code that protects it. They run from the Homebrew Launcher. On the XD-N4800 start it
with the SDLDR add-in (no patch needed, see the top-level
[README](../README.md#running-homebrew-sdldr--homebrew-launcher)). On the XD-A4800 the tools have been run through the one-time
[SDLOAD patch](../README.md#alternative-firmware-patch-xd-a4800); SDLDR hasn't been confirmed there yet.

## 1. Prepare the SD card

Copy everything in [`NOR_Patch/hbl/sdcard/`](../NOR_Patch/hbl/sdcard) to the root of a FAT32 card:

| Card file | What it is |
|---|---|
| [`SDBOOT.BIN`](../NOR_Patch/hbl/sdcard/SDBOOT.BIN) | Homebrew Launcher |
| [`OWNER.TXT`](../NOR_Patch/hbl/sdcard/OWNER.TXT) | The new name for NAMESET: first line, up to 26 characters |
| [`HOMEBREW/WHOAMI.BIN`](../NOR_Patch/hbl/sdcard/HOMEBREW/WHOAMI.BIN) | Show name + code |
| [`HOMEBREW/NAMESET.BIN`](../NOR_Patch/hbl/sdcard/HOMEBREW/NAMESET.BIN) | Set the name |
| [`HOMEBREW/RSTNAME.BIN`](../NOR_Patch/hbl/sdcard/HOMEBREW/RSTNAME.BIN) | Undo NAMESET |

Edit `OWNER.TXT` with the name you want before ejecting the card.

## 2. Run the tools

Open 類語例解辞典 ([F] in メニュー 国語系) on the XD-A4800, or the SDLDR add-in on the XD-N4800, to start the launcher. Cursor up/down to choose, 訳/決定 to run.

1. **WHOAMI** (read-only) shows the current owner name and its 4-digit code. Useful on a second-hand unit, and as a
   record before you change anything. Press 訳/決定 to go back.
2. **NAMESET** writes the first line of `OWNER.TXT` as the owner name. It saves the original settings file to
   `SYSRAM.BAK` and `FUNCSET.BAK` on the card first, then has the OS save the new name the same way the settings menu does. Unlike
   the built-in editor, it accepts spaces and lowercase. Run WHOAMI again or look at the メニュー screen to check.
3. **RSTNAME** puts the name from `FUNCSET.BAK` (or `SYSRAM.BAK`) back if you want the old one. Keep that file on the card until you're happy.
   Every unit uses the same backup names, so move the `.BAK` files off the card before using it in another unit.

### Power off vs. battery swap

Turning the unit off with the power key keeps its RAM alive, so any name change shows up again after power on.
The real test is a **battery swap**: with the batteries out, the unit reloads its settings from internal storage.
The name is kept in two files. NAMESET/RSTNAME **v2** and **v3** only saved the settings file, not the owner record
(`\\drv0\data\funcset.dat`) that the unit actually reloads the name from, so their name reverted after a battery
swap (seen 2026-12-21). **v4** saves both, using the same OS calls as the settings menu, and backs both up to the
card first (`SYSRAM.BAK`, `FUNCSET.BAK`). v4 was confirmed on the XD-A4800. **v5** adds the XD-N4800 and
units with no name set, and hasn't been run on hardware yet. To check it, run NAMESET, replace the batteries, then look
at the name.
Details: [`owner_name.md`](../XD-A4800/NOR_findings/owner_name.md#power-off-vs-battery-swap-why-v2-names-reverted).

To change the name through the built-in menu instead (シフト + 削除 → 環境設定 → ユーザー名設定), you need the
code WHOAMI shows.

## Source and background

- Sources: [`whoami.c`](../NOR_Patch/sdload/whoami.c), [`nameset.c`](../NOR_Patch/sdload/nameset.c),
  [`rstname.c`](../NOR_Patch/sdload/rstname.c), [`ossave.h`](../NOR_Patch/sdload/ossave.h); build steps in [`NOR_Patch/sdload/README.md`](../NOR_Patch/sdload/README.md).
- Where the name is stored and how the tools work: [`XD-A4800/NOR_findings/owner_name.md`](../XD-A4800/NOR_findings/owner_name.md).
- The RAM addresses are measured on the XD-A4800 (CY104). On other models they need re-finding first (see
  [`REPRODUCTION_GUIDE.md`](../REPRODUCTION_GUIDE.md), step 8).
