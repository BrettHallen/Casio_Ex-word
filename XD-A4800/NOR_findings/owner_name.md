# Owner name ("ユーザー名") on the XD-A4800

The owner name shows along the top of the メニュー screen and on the power-off ("See You") screen.
This note covers how it is set on-device, where it is stored, and why USB / naive file edits don't change it.

## Setting it on the device

The settings menu is **not** a tile on screen on this 2010 model. Open it with a key combo:

1. Press and release **シフト**, then press **削除**. (設定 is printed in blue above the 削除 key.)
   `設定項目` appears: 音声設定 / 環境設定 / 液晶パネル設定 / ソフトキーボード設定 / 優先設定 …
   (Note: シフト + メニュー opens 学習帳, not settings.)
2. Select **環境設定** → 訳/決定.
3. Scroll to **ユーザー名設定** → 訳/決定 (order: コントラスト設定, すぐ出るサーチ設定, ユーザー名設定, …).
4. **登録/変更** → 訳/決定. Then enter the name and pick a 敬称 (敬称をつけない / Mr. / Ms.).

### The password
Setting a 4-digit **password is optional**. If one is set, changing or deleting the name later asks for it.
If a password was set and is forgotten, Casio's only sanctioned route is to send the unit to repair for a
"password release" — there is no user-facing reset.
(Casio FAQ: https://www.casio.com/jp/support/exword/faq/category.exword@troubleshooting@password/ ;
XD-SP4850 manual p.197-199: https://support.casio.jp/storage/pdf/003/XDSP4850.pdf )

## Where the name is stored

File: `\\drv0\sys_bak\sysram.dat`, 2048 bytes. Layout (offsets):
- `0x0A`: marker string `_FLASH_IS_ALIVE_`.
- `0x23`: 1 byte = **敬称/title** (0 = none, 1 = Mr, 2 = Ms; observed 0x02).
- `0x24`: **name field**, 32 bytes, space-padded ASCII (printable part ~26 chars). "SHUN" was here.
- `0x40`+: a block of 32-bit counters (usage stats), not the name.

`sysram.dat` is a byte-for-byte image of the **live settings block**, the 2 KB of battery-backed RAM at
`0x8C000000`–`0x8C0007FF` (so file offset 0x24 = RAM `0x8C000024`, and the `_FLASH_IS_ALIVE_` marker is RAM
`0x8C00000A`). The name is NOT in the NOR firmware.

**Correction (2026-12-21): `sysram.dat` is not the copy that matters.** The name the menu and the See You screen
show comes from a second file, **`\\drv0\data\funcset.dat`** (0xBC bytes, plaintext), loaded at boot into RAM
`0x8C0F8F2C`–`0x8C0F8FE7`:
- `+0x44` (`0x8C0F8F70`): 2 words set by the menu on 登録/変更 (password/title state; cleared by 削除).
- `+0x4C` (`0x8C0F8F78`): **owner name**, 26 bytes, space-padded, NUL after.
- `+0x67` (`0x8C0F8F93`): **4-digit password**, ASCII, NUL after. So the "live RAM" password below is just this file loaded.
The menu's 登録/変更 handler (`0x802C0D58`) copies the edit buffer into that record and saves it with
`0x802C52AA("\\drv0\data\funcset.dat", 0x8C0F8F2C, 0xBC, 1)`; 削除 (`0x802C0DC6`) blanks it and saves the same way.
See [Power off vs. battery swap](#power-off-vs-battery-swap-why-v2-names-reverted).
The add-in auth key in `\\drv0\authinfo.inf` is unrelated (that's libexword `dict auth`, not the menu password).
The 4-digit password is **not** kept in `sysram.dat` (nor any dumped `\\drv0` file) in plaintext. A password *was* set on this unit — see the next section for where it actually lives.

## The 4-digit password — found in live RAM

The password is **not** stored in plaintext in `sysram.dat` or any dumped `\\drv0` file. It is loaded into
**live RAM**, right next to the active copy of the owner name. A full 1 MB RAM dump
(`\\crd0\MEMDUMP.BIN`, RAM `0x8C000000`–`0x8C0FFFFF`; read-only tool `_archive/NOR_Patch/sdload/memdump.c`) contained
**exactly one** 4-digit ASCII value in the entire megabyte:

```
0x8C0F8F78  "SHUN" + spaces     <- owner name, working copy (filled by the name copier at 0x802D4280)
0x8C0F8F93  "5610"              <- the 4 password digits, ASCII, bounded by NUL
```

So on this unit the owner password is **5610**. The digits sit at a fixed offset (0x1B) after the name copy at
`0x8C0F8F78`, so a reveal tool only has to read 4 bytes at `0x8C0F8F93` — no reverse-engineering of the
password-compare routine is needed. This is the reusable trick for a second-hand unit whose previous owner's
password is unknown: dump RAM (or read that address directly) and the digits are there in the clear.

Scope note: this is the **owner-name** password (the one guarding `登録/変更`). The address-book / personal-data apps use a *separate* password with its own strings and storage; reading this address does not reveal that one.

## Why USB and naive edits don't work

- **USB / libexword:** `list` shows `sys_bak`, but `setpath` into it fails. Over OBEX only UPPERCASE folders
  (SOUND, CASIOTXT) are enterable; lowercase ones (sys_bak, data, …) are not. So `sysram.dat` can't be reached
  over USB — the editor has to run on the device.
- **Plain homebrew file writes on `\\drv0` don't reliably reach flash:** an in-place overwrite through the
  syscalls left the file unchanged (size stayed 2048, content unchanged, yet the write returned success), and a
  delete + create + write *looked* like it worked (re-read showed the new bytes) but was lost on a battery swap. The
  OS's own writers use a journaled open (mode `0x44`) whose close also syncs the drive; homebrew opens with mode 2
  skip both. So don't write `sysram.dat` directly at all: change RAM and let the OS save it (NAMESET v3, below).
  (Archived probes: `_archive/NOR_Patch/sdload/` — DRVTEST write probe, SNDIAG read-only dump, SETNAME.)
- **Answered (2026-12-21):** power off/on keeps RAM, so it never re-reads the file; only a cold boot does. See next section.

## Power off vs. battery swap (why v2 names reverted)

Observed 2026-12-21: a name set with NAMESET v2 ("Clueless Engineer") survived power off/on, but after the
batteries were replaced the unit showed CLUELESSENGINEER again, the name last set through the 設定 menu.

What the firmware does (C104 dump, B image; addresses are vaddr):
- **Power key off is standby.** RAM stays powered, and the OS checks an on-chip marker `"SYSTEM RAM OK  "` at
  `0xFD800400` on wake (check `0x80066376`, write `0x80066340`). With the marker intact it skips the file and keeps
  using RAM, so *anything* written to RAM `0x8C000024` survives power off/on, whether or not the file was saved.
- **Battery swap = cold boot.** The marker is gone, so boot step `0x800358DA` (1) runs the `\\drv0` journal
  recovery (`0x80041368` → `0x8003E116`, which rolls back any unfinished writes listed in
  `\\drv0\sys_bak\bak_list.dat`), then (2) reads `sysram.dat` (2048 bytes) back into `0x8C000000`
  (`0x8003D12A`, mode `0x41`). If that read fails it falls back to factory defaults.
- **How the OS saves it.** `0x8003D1A4` (file-service call #19, B table `0x801389F0`; the OS reaches it through
  the thunk `0x80350E68`, which jumps via `*(0xFD800334)` with `r0 = 0x13`) opens `sysram.dat` journaled (mode
  `0x44`, or `0x144` to create), writes the 2 KB block from `0x8C000000` and closes it. The journaled open makes a
  backup and logs it in `bak_list.dat`; the close commits it and syncs the drive (`0x800877BC`). Settings screens
  call it after a change, and the shutdown handlers (`0x80054536` / `0x800545E2`) call it too. It refuses while
  `0x8C019830` is set (storage handed over, e.g. USB) and the OS only calls it when service `0xFD800344` #13
  (thunk `0x80350EA4`) says OK.
- **Why v2 lost the name (first theory).** v2 deleted and re-created `sysram.dat` with mode 2 opens: no journal,
  no sync. That was a real flaw, but fixing it (v3) wasn't enough: see the `funcset.dat` correction below.

**v3 attempt (failed on HW 2026-12-21):** wrote RAM, then called the OS's own `sysram.dat` save (thunk
`0x80350E68`, `r4 = 0x8C000000`, `r5 = 0x800`). After a battery swap the name still came back as CLUELESSENGINEER.

**Real cause:** the menu-visible name lives in `\\drv0\data\funcset.dat` (see above), which neither v2 nor v3 ever
saved. RAM `0x8C0F8F78` (which both versions wrote, and called the "display copy") *is* that file's record in RAM,
so the new name showed until the batteries came out; a cold boot then reloaded the old record from the file.

**Fix (NAMESET/RSTNAME v4):** write the name into both RAM copies, then call the two OS save routines the menu uses:
`0x802C52AA` for `funcset.dat` (with the OS's own path string at `0x8035FE81`) and thunk `0x80350E68` for
`sysram.dat`. Backups go to `\\crd0\FUNCSET.BAK` and `\\crd0\SYSRAM.BAK` first. NAMESET checks that the name in
`funcset.dat` matches RAM `0x8C0F8F78` before touching anything, and both tools check the OS code bytes and refuse
on any other firmware. Helper: `homebrew/sdload/ossave.h`. Status: **confirmed on hardware 2026-12-21**
(name survives a battery swap). v5 adds the XD-N4800 and units with no name set, by also setting the "name registered" flag
at record `+0x48` (`+0x44` is the title). The menu only shows the name while that flag is 1; 削除 clears it and fills the
name and password with spaces.

## Setting the name with homebrew (NAMESET) — spaces + lowercase

The on-device name entry on the XD-A4800 is **uppercase-only and has no space key** (confirmed 2026-12-20: the
記号 key, シフト+記号 and the ？ key all fail to insert a space). The manual shows the space only as a key icon that
isn't reproducible, and on this model nothing enters one.

`NAMESET.BIN` (`homebrew/sdload/nameset.c`) sets the owner name **without the keyboard**: it reads the new name
from `\\crd0\OWNER.TXT` and writes 26 bytes into the live settings region in RAM (`0x8C000024`) and the display
copy (`0x8C0F8F78`, really the `funcset.dat` owner record). v4 backs up both files to the card, then saves
`funcset.dat` and `sysram.dat` with the OS's own routines so the name should survive a battery swap (v2 and v3
missed `funcset.dat` and only survived power off/on; see above). It leaves the password (`0x8C0F8F93`) and the flag bytes after the name untouched.

**Homebrew-only bonus:** because it writes the raw bytes, NAMESET can set characters the official 設定 menu refuses —
the name can contain **spaces and lowercase letters** (verified on HW: "Clueless Engineer"). The built-in editor
only allows uppercase A–Z with no space.

## Settings key (photo)
`owner_name_settings_key.jpg` — 設定 printed above the 削除 key.

## Screen-by-screen (English), as photographed

1. **学習帳 (Study Book)** — what you get from シフト + メニュー (the *wrong* combo for settings):
   "Study Book — A: Marker word-book, B: Notes, C: Sticky notes, D: Flash cards. Choose with ▲/▼ and press 訳/決定."
2. **Keyboard** — 設定 (Settings) is printed in blue above the **削除 (Delete)** key. So settings = シフト then 削除.
3. **設定項目 (Settings menu)**:
   "Voice settings / Environment settings / LCD-panel settings / Soft-keyboard settings / Priority settings.
   Choose one and press the Enter (訳/決定) key."
4. **環境設定 (Environment settings)** — two columns:
   left: Key-press sound / Auto power-off / Handwriting recognition / Sensor / Quick-search;
   right: Input / Keyboard / Battery / **User-name settings (ユーザー名設定)**.
   "Choose one and press 訳/決定."
5. **ユーザー名設定 (User-name settings)**:
   "Register/Change (登録/変更) | Delete (削除). Choose and press the Enter key."
6. **登録済みのパスワード（4桁の数字）の確認** = "Confirm the registered password (4-digit number)":
   "[ _ ]  Enter it and press the Enter key." (This appears only if a password was set — it was on this unit.)

Related screen:
- **ライブラリー → カード保存辞書 (Library, Card-stored-dictionaries tab)** — where a homebrew program lands when it exits:
  "Library. Remaining ~138.4 MB. [A] NOR Dumper v1.2.  ◀/▶ choose a category; ▲/▼ choose a card-stored dictionary,
  then press 訳/決定."
