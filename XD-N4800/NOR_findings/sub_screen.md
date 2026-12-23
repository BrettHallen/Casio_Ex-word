# Drawing on the small touch panel (XD-N4800, XD-B, XD-D)

The colour panel above the keyboard (2.6", 240 x 96) can be driven from homebrew. The OS keeps a picture of it in ordinary
RAM and has simple routines to send that picture to the panel, and it reads the panel's touch layer with the CPU's own ADC.

**Status (2026-12-23):** worked out from the C468 NOR dump. The first version of the test program
[`SUBSCR`](../../homebrew/sdload/demos/subscr.c) **worked on a real XD-N4800** (run by Brett). The current version also supports the
XD-B and XD-D generations. It passes in an SH-4 emulator running real OS code, and **has not been run on any unit yet**.

NOR offset = address - `0x80000000`. Unless it says otherwise, addresses are for the XD-N4800 (CY468, OS 01.01).

## Which models

| Model | Code | Status |
|---|---|---|
| XD-N4800 | CY468 | First version **confirmed on the unit**. Current version: emulator only, needs one more run |
| XD-B6800 | CY163 | **Needs a test on a real unit.** No dump. Nearest images tested: CY167, CY197 |
| XD-D4850 | CY425 | **Needs a test on a real unit.** No dump. Nearest images tested: CY405, CY410, CY413, CY436 |
| XD-D6100 | CY423 | **Needs a test on a real unit.** No dump. Same images as the XD-D4850 |
| XD-D5900MED | CY419 | Should be covered like the other XD-D models, but **do not test on it**: this unit stays stock |
| XD-A4800 and other XD-A | CY104, 102, 113, 126 | Different panel. The code switches itself off (checked in the emulator) |

The nearest images come from [dictdump](https://github.com/dictdump/dictdump): CY167 (XD-B9800), CY197 (E-B800), CY405 (XD-D10000),
CY410 (XD-D9800), CY413 (XD-D7300) and CY436 (E-D800).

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
  `ss_close`. It finds the OS routines itself, see [other models](#other-models), and does nothing on firmware it doesn't recognise.
- [`homebrew/sdload/demos/subscr.c`](../../homebrew/sdload/demos/subscr.c) (`SUBSCR.BIN`, 7 KB): a test card, then a sketch pad.
  It writes nothing to flash, internal storage or the card.
- [`homebrew/exzim`](../../homebrew/exzim): EXZIM shows its status line and what the player carries there (not run on a unit yet).
- `homebrew/sdload/demos/tests/run_subscr.sh`: the emulator test, for the dumps in this repository or any others you give it. The panel controller, touch layer and ADC are models
  written from the code above, so the test shows that the program and the OS code fit together. It can't show how the
  hardware behaves; only a run on the unit does. Delays, the wake calls and the driver on / off pair are stubbed.

![Test card and sketch pad in the emulator](../../homebrew/sdload/demos/subscr_preview.png)

## Running the demo

`SUBSCR.BIN` is on the ready-made card (`homebrew/hbl/sdcard/`). Start it from the launcher. Any key, or a touch on the panel, goes from
the test card to the sketch pad. EXIT on the panel or 訳/決定 leaves.

- **Main screen:** whether the panel and the OS touch driver were on, the four calibration numbers, the firmware code (such as `C163`)
  and the six addresses the search found.
- **Test card:** a red frame on the edge of the visible area, bars in red, green, blue, cyan, pink, yellow, black and white,
  and a grey ramp.
- **Sketch pad:** draws under the stylus in five colours, with CLEAR and EXIT buttons.
- **On exit:** the OS's picture comes back.

### Testing a new model

The launcher has to run first. Its SDLDR add-in is confirmed on the XD-N4800 only, so on the XD-B6800, XD-D4850 and XD-D6100 that is
part of the test. If the launcher starts but its keys don't work, copy `SUBSCR.BIN` to the card root as `SDBOOT.BIN`: SUBSCR needs no keys.

1. Take a photo of the main screen while the test card is showing. It has everything needed to tell what happened.
2. Check that the red frame shows on all four sides of the panel and that the colours match their labels.
3. On the sketch pad, check that the ink is under the stylus, also near the edges.
4. Leave with EXIT and check that the OS's picture is back and its touch buttons still work.

If it says "This firmware's panel code isn't one it knows", nothing was called or changed. The photo then shows which parts were
missing (`00000000`), and the next step is a NOR dump of that unit.

Result on the XD-N4800 with the first version, 2026-12-23: "worked perfectly". Not noted at the time: the calibration numbers, and
whether the grey ramp is smooth or in steps. Casio's own pictures here use at most 16 colours, so the panel's real colour depth is
still unknown.

If a program of yours leaves the panel in a bad state, RESET is enough: only RAM and the panel's registers are changed.

## Other models

The XD-B and XD-D generations have the same driver at other addresses. Checked in all six dictdump images above against C468:

- The controller set-up table is byte-identical, and the calibration is at the same address (`0x8C000044`).
- Set-up, display off, send picture, touch driver on / off, pen detection and ADC set-up are the same instruction for instruction,
  with the same hardware addresses. Only the addresses of other functions and of variables differ.
- The one-row routine is a little different in CY167 and CY197 but takes the same arguments.
- Display on (64) differs because the XD-N4800 adds a check of one more variable. That had been an open question.

### Why not the service numbers

The OS has a table of display services with the same numbers on every one of these models. The pointer at `0xFD800328` leads to a dispatcher
that takes the number in r0 and the arguments in r4-r7. It isn't enough here, for two reasons:

- The one-row routine and all the touch routines have no number.
- The XD-A generation has the same dispatcher and also a model flag `0x40`, but a different panel behind it. A number alone doesn't show which
  driver will answer.

### What we do instead

`ss_open()` searches the OS in flash (`0x80020000`-`0x800C0000`) for six pieces of code. Each is recognised by a hash of 32 to 100
instructions and the hardware constants they load, leaving out the parts that differ between models. The rest follows from those six:
the one-row routine is the one "send picture" calls, and the variables are the ones the code itself loads. All six must be found
exactly once, or nothing is called. The search is about 15 million instructions, so expect a short pause when a program starts.

| | setup | off | send | touch | pen | adc |
|---|---|---|---|---|---|---|
| CY167 | `80066618` | `8006673A` | `80066BF2` | `80080E08` | `80081BD4` | `800256CA` |
| CY197 | `80066860` | `80066982` | `80066E3A` | `80081028` | `80081DF4` | `800256CA` |
| CY405 | `80073D44` | `80073E66` | `8007431E` | `800920D8` | `80092EAC` | `80024C42` |
| CY410, CY413 | `80076958` | `80076A7A` | `80076F32` | `80094F4C` | `80095D20` | `80024C52` |
| CY436 | `80076980` | `80076AA2` | `80076F5A` | `80094F58` | `80095D2C` | `80024C52` |
| CY468 | `80079808` | `80079936` | `80079DF2` | `80099BF0` | `8009ABC0` | `80024CC2` |

The set-up, off and send addresses match entries 62, 65 and 69 of each image's display service table. In the emulator all seven images
pass with the panel on and off at the start, and SUBSCR leaves the panel alone if the unit has none. It also refuses the four XD-A images, an image
with one hardware address changed and one with a second copy of a routine.

Not covered on the XD-B and XD-D: `os_wake()` in `oswake.h` doesn't know their addresses yet, so both screens dim after a minute as usual.
