# Owner name tools (XD-A4800)

Three small homebrew programs for the owner name ("ユーザー名") shown on the メニュー screen and the power-off
screen, plus the 4-digit code that protects it. They run from the Homebrew Launcher, so the unit needs the one-time
SDLOAD patch first (see the top-level [README](../README.md#running-homebrew-on-the-xd-a4800-dataplus-5--cy104)).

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

Open 類語例解辞典 ([F] in メニュー 国語系) to start the launcher. Cursor up/down to choose, 訳/決定 to run.

1. **WHOAMI** (read-only) shows the current owner name and its 4-digit code. Useful on a second-hand unit, and as a
   record before you change anything. Press 訳/決定 to go back.
2. **NAMESET** writes the first line of `OWNER.TXT` as the owner name. It saves the original settings file to
   `SYSRAM.BAK` on the card first. Unlike the built-in editor, it accepts spaces and lowercase. Run WHOAMI again or
   look at the メニュー screen to check.
3. **RSTNAME** puts `SYSRAM.BAK` back if you want the old name. Keep that file on the card until you're happy.

To change the name through the built-in menu instead (シフト + 削除 → 環境設定 → ユーザー名設定), you need the
code WHOAMI shows.

## Source and background

- Sources: [`whoami.c`](../NOR_Patch/sdload/whoami.c), [`nameset.c`](../NOR_Patch/sdload/nameset.c),
  [`rstname.c`](../NOR_Patch/sdload/rstname.c); build steps in [`NOR_Patch/sdload/README.md`](../NOR_Patch/sdload/README.md).
- Where the name is stored and how the tools work: [`XD-A4800/NOR_findings/owner_name.md`](../XD-A4800/NOR_findings/owner_name.md).
- The RAM addresses are measured on the XD-A4800 (CY104). On other models they need re-finding first (see
  [`REPRODUCTION_GUIDE.md`](../REPRODUCTION_GUIDE.md), step 8).
