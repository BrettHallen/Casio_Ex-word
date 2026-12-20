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

The name is NOT in the NOR firmware dump — it lives only in this internal-storage file.
The add-in auth key in `\\drv0\authinfo.inf` is unrelated (that's libexword `dict auth`, not the menu password).
The 4-digit password is **not** kept in `sysram.dat` (nor any dumped `\\drv0` file) in plaintext. A password *was* set on this unit — see the next section for where it actually lives.

## The 4-digit password — found in live RAM

The password is **not** stored in plaintext in `sysram.dat` or any dumped `\\drv0` file. It is loaded into
**live RAM**, right next to the active copy of the owner name. A full 1 MB RAM dump
(`\\crd0\MEMDUMP.BIN`, RAM `0x8C000000`–`0x8C0FFFFF`; read-only tool `NOR_Patch/sdload/memdump.c`) contained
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
- **On-device file writes are create-only:** the OS file API does NOT commit an in-place overwrite of an existing
  file. Opening an existing file for write and writing it back leaves the file unchanged (verified: size stayed
  2048, content unchanged, yet the write call returned success). A write only sticks on a **freshly created** file.
  So to edit `sysram.dat` you must read it, delete it, then create + write a new copy.
  (Tools: `NOR_Patch/sdload/` — DRVTEST write probe, SNDIAG read-only dump, SETNAME/RSTNAME v2 which
  back up to `\\crd0\SYSRAM.BAK`, delete, then create+write, keeping the original in RAM for recovery.)
- **Still to confirm:** whether the OS keeps `sysram.dat` in RAM and rewrites it at power-off (which would revert
  a file edit). Test = run SETNAME, power-cycle, check the name.

## Setting the name with homebrew (NAMESET) — spaces + lowercase

The on-device name entry on the XD-A4800 is **uppercase-only and has no space key** (confirmed 2026-12-20: the
記号 key, シフト+記号 and the ？ key all fail to insert a space). The manual shows the space only as a key icon that
isn't reproducible, and on this model nothing enters one.

`NAMESET.BIN` (`NOR_Patch/sdload/nameset.c`) sets the owner name **without the keyboard**: it reads the new name
from `\\crd0\OWNER.TXT` and writes 26 bytes into the live settings region in RAM (`0x8C000024`) and the display
copy (`0x8C0F8F78`), then backs up `sysram.dat` to `\\crd0\SYSRAM.BAK` and delete+create-writes `sysram.dat` so the
change survives a power cycle. It leaves the password (`0x8C0F8F93`) and the flag bytes after the name untouched.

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
