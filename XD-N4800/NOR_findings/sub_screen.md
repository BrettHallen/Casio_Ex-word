# XD-N4800: drawing on the small touch panel

The colour panel above the keyboard (2.6", 240 x 96) can be driven from homebrew. The OS keeps a picture of it in ordinary
RAM and has simple routines to send that picture to the panel, and it reads the panel's touch layer with the CPU's own ADC.

**Status (2026-12-23):** worked out from the C468 NOR dump. The test program
[`SUBSCR`](../../homebrew/sdload/demos/subscr.c) passes in an SH-4 emulator running the real OS code from the dump.
**Nothing here has run on a real unit yet**; see [what to check](#what-to-check-on-the-unit).

NOR offset = address - `0x80000000`. All addresses are for the XD-N4800 (CY468, OS 01.01).

## In short

| | |
|---|---|
| Visible area | 240 x 96 |
| Controller memory used | 244 x 99. The visible area starts at (2, 1) |
| Pixel format | RGB565, one 16-bit word a pixel, big-endian in memory |
| OS's copy of the picture | `0x8C01AC96`, 244 pixels (488 bytes) a row, 99 rows, 48,312 bytes, ends at `0x8C02694E` |
| Panel port | `0xB8000000`, 16-bit. The main screen is `0xB4000000` |
| Register / data select | port `0xA405013C` bit 2: 0 = register number, 1 = data. The main screen uses bit 4 |
| Reset line | port `0xA4050138` bit 3 |

The picture is not scanned out of RAM. Changing the RAM copy does nothing until it is sent to the panel, and the panel
keeps showing what it was last sent.

**Evidence for the format.** The "お気に入り / 登録" screen in Brett's photo is stored at NOR `0x169A6CC` as a 240 x 96 picture
with 4 bits a pixel and a 16-entry colour table. Decoded as RGB565 it matches the photo: black, blue `001F`, cyan `07FF` and
white `FFFF`. Red and blue swapped would make the title bar red and yellow. The application's drawing code
(`0x80335A1A`, `0x80335B0A`, `0x8033FB0C`) adds 2 to x and 1 to y, and the button code (`0x80335B54`) rejects anything
beyond 240 x 96.

## Panel controller

Write a register number with the select bit low, then its value with it high. The set-up table is at `0x801AB14C`
(pairs of register, value, ending in 0; register `0x60` there means "wait"). The registers used when drawing:

| Register | Meaning |
|---|---|
| `0x20`, `0x21` | write position: y, and x + 6 |
| `0x50`, `0x51` | window top, bottom (y) |
| `0x52`, `0x53` | window left, right (x + 6) |
| `0x22` | pixel data follows. x goes up after each pixel, then wraps to the next row |
| `0x07` | display on / off |
| `0xD6` | backlight level, with port `0xA405012E` bit 1. Levels 1-5, table at `0x801AB200` |
| `0x90` | frame timing; reads back `0x111` or `0x116` |

The numbers look like the ILI9325 / R61505 family of controllers. That is a guess; the chip hasn't been identified.

## OS routines

They use the normal C calling convention (r4-r7, result in r0). The number is the routine's place in the OS's display
service table (`0x80165D70`), see [other models](#other-models).

| Address | No. | What it does |
|---|---|---|
| `0x8007C066` | | model flags; bit `0x40` = has this panel (from port `0xA405013A` bit 1) |
| `0x8007979C` | 61 | 1 if the controller has been set up. State word `0x8C026950`: bit 0 = set up, bit 1 = on |
| `0x800797BE` | | 1 if the display is on |
| `0x80079808` (mode) | 62 | sets the controller up if needed, then 1 = clear and turn on, 2 = send the picture (only if on), 3 = clear, 4 = send the picture |
| `0x8007990C` / `0x80079936` | 64 / 65 | display on / off |
| `0x80079D8A` | 68 | fills the panel and the RAM copy with white |
| `0x80079DF2` | 69 | **sends the whole RAM copy** |
| `0x80079E42` (rect) | 70 | sends a rectangle: four words x0, y0, x1, y1, corners included |
| `0x80079676` (x, y, w, pixels) | | **sends one row of pixels from any address.** Interrupts are masked for that row only |
| `0x80079EF8` (bitmap) | 71 | draws a bitmap into the RAM copy. Words: x, y, format << 12 + w, h, pointer; format 0 = 1 bit, 2 = RGB565 |
| `0x8007A25A` (rect) | 74 | fills a rectangle in the RAM copy |
| `0x80079DD6` | 95 | returns the address of the RAM copy |
| `0x80079B94` / `0x80079BA0` (colour) | 100 / 102 | set the two colours the routines above use |
| `0x80079BAC` (level) | 93 | backlight level 1-5. `0x80079C48` restores the user's level, and `os_wake()` already ends up calling it |

Two ways to draw follow from this:

1. **Straight to the panel** with `0x80079676`, one row at a time. No picture buffer is needed, which matters because a
   homebrew program only has a 30 KB window and a full picture is 45 KB. The OS's RAM copy stays untouched, so calling
   `0x80079DF2` on exit brings back whatever the OS was showing. This is what our code does.
2. **Into the RAM copy**, then send it. Simpler for reading pixels back, but it destroys the OS's picture.

## Touch

The panel's touch layer is resistive and wired to the CPU's ADC. It is the "panel 1" that `oswake.h` already uses for
pen up / down. The OS's calibration screen (`0x8009ACA6`) draws its targets on this panel with the routines above and
reads them through the ADC, which settles that panel 1 is this one. The main screen is panel 2, on I2C.

Reading a position, in the OS's order:

| Step | Address |
|---|---|
| Sense the pen, is it down?, stop sensing | `0x8009ABC0`, `0x8009AC2C`, `0x8009ABF6` |
| Stop the ADC, then set up the four-channel scan | `0x80024C6E`, `0x80024CC2` |
| Start the scan | `0xA461008A` bit 13. The OS also sets bit 14 (interrupt when done); we leave that off and wait for bit 13 to clear |
| Read four values (`0xA4610080`-`86`, top 10 bits) | `0x80024B86` (u16[4]) |
| Check that the two readings of each axis agree within 64 | `0x80024A90` (u16[4]) |
| Combine them into raw x, y (0-1023) | `0x80024A56` (u16 xy[2], u16[4]) |

Raw to pixel (`0x8009A876`) uses the calibration the user made in the settings, at `0x8C000044`: origin x, origin y,
scale x, scale y.

    pixel = (raw - origin) * 256 / scale

The result counts from 1 at the first pixel of the 244 x 99 area (the calibration targets are centred on x = 9 and 234,
y = 8 and 90 and stored as 10, +225 and 9, +82). So for the visible area: **x = result - 3, y = result - 2**.

While the OS's own touch driver is on (`0x8C026D32` = 1) its interrupt handler uses the same ADC. `0x80099BF0` turns it
off and `0x80099C70` back on. It covers both touch panels.

## Our code

- [`homebrew/sdload/subscr.h`](../../homebrew/sdload/subscr.h): `ss_open`, `ss_line`, `ss_fill`, `ss_text`, `ss_touch`,
  `ss_close`. It compares the first code words of all 18 OS routines it calls and does nothing on any other firmware.
- [`homebrew/sdload/demos/subscr.c`](../../homebrew/sdload/demos/subscr.c) (`SUBSCR.BIN`, 6 KB): a test card, then a sketch pad.
  It writes nothing to flash, internal storage or the card.
- `homebrew/sdload/demos/tests/run_subscr.sh`: the emulator test. The panel controller, touch layer and ADC are models
  written from the code above, so the test shows that the program and the OS code fit together. It can't show that the
  hardware behaves the way we read it. Delays, the wake calls and the driver on / off pair are stubbed.

![Test card and sketch pad in the emulator](../../homebrew/sdload/demos/subscr_preview.png)

## What to check on the unit

Copy `SUBSCR.BIN` to `\HOMEBREW\` on the card and start it from the launcher.

1. The first lines on the main screen: was the panel on, was the OS touch driver on, and the four calibration numbers.
2. Test card: is the red frame visible on all four sides? This checks the (2, 1) offset.
3. Are the bars red, green, blue, cyan, pink, yellow, black, white in that order? Is the grey ramp smooth or in a few steps?
   Casio's own pictures here use at most 16 colours, so the panel's real colour depth is unknown.
4. Sketch pad: does the ink appear under the stylus, all the way to the corners? If touch does nothing but drawing works,
   the likely cause is waiting for the ADC without its interrupt.
5. After 訳/決定, does the OS's picture come back, and do both touch screens still work in the menus?

If something goes wrong, RESET is enough: only RAM and the panel's registers are changed.

## Other models

The same driver is in the XD-B and XD-D generations. In the public
[dictdump](https://github.com/dictdump/dictdump) images of CY167 (XD-B9800), CY197 (E-B800), CY405 (XD-D10000) and CY413
(XD-D7300), the controller set-up table is byte-identical and the display service table is there with the main drawing
routines at the same numbers. The addresses differ. This should carry over to the XD-B6800, XD-D4850, XD-D5900MED and XD-D6100, but there is no
dump of those yet.

The numbers offer a way to avoid per-model addresses: the pointer at `0xFD800328` leads to a dispatcher that takes the number
in r0 and the arguments in r4-r7, which is how Casio's application code calls these routines. The opening
instructions of 61, 62, 65, 69, 70, 74 and 95 match in all five dumps. Those of 64 (display on) and 71 (bitmap) don't, and why
hasn't been looked into. The one-row routine and the touch routines have no number, so a version for all models would
write rows to the panel port itself. Not built yet.
