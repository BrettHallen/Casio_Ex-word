# XD-LP4700 (DATAPLUS 2)

Status: **keyboard translated; Test Menu reached with pattern 2; USB working with patched libexword via a dock** (2026-12-21).

- Keyboard in English: [`Keyboard_English.md`](Keyboard_English.md) and [`Images/XD-LP4700_Keyboard_English.png`](Images/XD-LP4700_Keyboard_English.png)
- Generation: DATAPLUS 2 (2005), 480x320 mono FSTN screen, SD card slot, USB, RESET button on the underside.
- Model code **L127** (Test Menu popup). dictscript's model list gives product ID 88. PVOS version not yet known (the popup shows OS/APL versions only).

## Firmware
- Model No. L127
- OS Ver. 02.20 2005/06/23 21:20
- APL Ver. 02.20 2005/08/09 15:54
- DATA1 Ver. 02.00 2005/08/09 09:27
- DATA2 Ver. 02.00 2005/08/09 09:28 

## Test Menu items

![Test Menu](Images/Casio_EX-word_XD-LP4700_Test_Menu.jpeg)

| # | Item | Notes |
|---|---|---|
| 1 | HK COB AUTO CHECK-1 | Factory self-test (display/COB). Not tried |
| 2 | HK COB AUTO CHECK-2 | Factory self-test. Not tried |
| 3 | PATTERN AUTO CHECK-1 | LCD pattern test. Not tried |
| 4 | PATTERN AUTO CHECK-2 | LCD pattern test. Not tried |
| 5 | FUNC AUTO CHECK | Function self-test. Not tried |
| 6 | MANUAL CHECK | Manual key/LCD check. Not tried |
| 7 | VERSION | Firmware versions. Read-only, safe |
| 8 | OS UPDATE | SD-card loader: the route used for NOR dumps on DP4 to DP7 |
| 9 | RESET | Factory reset of user data. Clears the stored owner name and passcode (tested 2026-12-21), along with other settings. See below |

**Clearing a locked owner name / passcode (second-hand units):** `9 RESET` wipes the stored owner name and passcode
with no homebrew needed. It is a full reset of user data, not just the name. Expect settings to go back to defaults, and
assume saved items (word notebook, history, bookmarks) are lost too. It is not expected to touch the firmware or the
built-in dictionaries. Unlike the RESET button on the underside, which only restarts the unit, this item clears the stored data.

Same 9-item layout as the DP5 Test Menu, so `8 OS UPDATE` is very likely the same kind of SD-card loader
(DP5: `UPDADNZ..1.BIN` with a `CASIO CY10x ADDIN…` header; DP4: `UPDADN2.BIN` with `CASIO LY80x ADDIN…`).
What file name and header L127 expects is not known yet, and we have no DP2 firmware image to read it from.

## Test Menu: combos to try

The combo that works on our DP4 to DP7 units ("pattern 1") did nothing on this unit. The Brain wiki EX-word page lists
two known entry combos and says either can apply to older units:

**Pattern 1** (tried, no response):
unit off, hold **戻る/リスト** + **▲▲ (page up)**, then hold **ON/OFF** about 5 s. At the Model/BIOS/OS popup, press **▶ ▶ 訳/決定**.

**Pattern 2** (confirmed on our XD-LP4700, 2026-12-21):
1. Turn the unit off with ON/OFF.
2. Hold **◀ (cursor left)** + **戻る/リスト** + **削除 (Delete)**, then hold **ON/OFF** for about 5 s.
   Some units don't need 削除: if nothing happens, try **◀** + **戻る/リスト** + ON/OFF.
3. When the popup with Model/BIOS/OS appears, press **▶ ▶ 訳/決定** before it disappears.
4. Two beeps, then the TEST MENU.

Tips:
- Press the RESET button on the underside first so you start from a cold boot, and try with the lid fully open.
- Don't let go of the held keys until the popup appears.
- Leave the Test Menu with the RESET button on the underside (restart only). Test Menu item `9 RESET` wipes user data instead (see above).
- **Only read things in the Test Menu** (photograph the screen). Apart from `9 RESET` (user-data wipe, tested), don't run other items: we have no NOR backup for this unit.

Pattern 2 brought up the Test Menu on our unit. Pattern 1 does not work on this DP2.

## USB connection

Status: **working with patched libexword through a USB dock** (2026-12-21): `connect text`, `model` and `list` all work.

Two things are needed:

1. **Connect through a USB 2.0 hub or dock.** Plugged straight into the Apple Silicon Mac, Casio's vendor request
   fails with an I/O error and every endpoint stalls. Through a dock it succeeds.
2. **Patched libexword:** [`usb_probe/libexword-dp2-host-ready.patch`](usb_probe/libexword-dp2-host-ready.patch).
   It (a) sends Casio's "host ready" vendor request (0x41/0x01) after claiming the interface, waits 1.5 s and clears
   the pipe halts, (b) accepts the DP2's plain 7-byte OBEX connect reply (DP3+ send 10 bytes) and uses its 2 KB MTU,
   and (c) adds the model to `models.txt`. Checked harmless on DP5: the XD-A4800 still connects with the patched build. Apply from the libexword checkout with
   `git apply …/libexword-dp2-host-ready.patch && make && sudo make install`.

Steps: dictionary ライブラリー → 通信する → 訳/決定 (the unit only attaches to USB at this point), then
`exword` → `connect text`. Library mode is untested on DP2.

`model` reports **`gy131,ON,0220`**, sub-model **`gy127`** (matches Test Menu model L127, OS 02.20).
Internal memory (`\_INTERNAL_00\`) `list`:

```
<tango>  fncinf.cjs  <data>  <cj900>  <cj900_01> … <cj900_05>
drvvi.inf  crdvi.inf  siorivi.inf  username.inf  <stdy0>  drv.inf  line.inf  temp.inf
```

Through the dock, `dp2probe` got: vendor request OK, then for the libexword-style connect
`00 80 00 0A 20 40 10 00 40 00 20` the sequence ack `00` and the OBEX reply `A0 00 07 11 00 08 00`
(success, version 0x11, MTU 0x0800). The probe's following *plain* OBEX connect then stalled the pipes, which is the
probe's fault: only the sequence-byte framing is valid.

Details:

- On the dictionary: ライブラリー → 通信する. The screen asks you to start EX-word Library and press 訳/決定. The unit only
  appears on USB **after** 訳/決定 is pressed, as `07cf:6101`, product name `CESG502` (no "Casio" in the name, so
  `system_profiler | grep -i casio` misses it; use `ioreg -p IOUSB`). The screen never changes to a "waiting" message.
- Descriptors: interface 0 class ff/00/ff, bulk IN 0x82, bulk OUT 0x01, **interrupt IN 0x83** (8 bytes). libexword
  ignores the interrupt endpoint.
- libexword `connect` (all modes): the connect packet is written, but no sequence-byte reply comes back (timeout).
  The device accepts two writes, then stops taking data.
- Casio's Windows driver (`CESG502.sys` from TextLoader 3.10, "PVUSB") sends one vendor control request in
  StartDevice right after configuring: bmRequestType `0x41`, bRequest `0x01`, wValue 0, wIndex 0, wLength 0, and ignores
  the result. Direct to the Mac this request fails with an I/O error and every endpoint stalls (no re-enumeration).
  Through a USB dock it succeeds.
- TextLoader's own packet layer (`pkt_io.dll`, `obex2_in.dll`) uses the same sequence-byte OBEX framing and connect layout
  as libexword, and only issues pipe reset/abort IOCTLs. So nothing else obvious is missing on the PC side.

Probe tool: [`usb_probe/dp2probe.c`](usb_probe/dp2probe.c)
(`cc -O2 -o dp2probe dp2probe.c $(pkg-config --cflags --libs libusb-1.0)`).

