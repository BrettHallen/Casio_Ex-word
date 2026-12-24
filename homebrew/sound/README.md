# SNDTEST: sound on the XD-N4800

Plays beeps and a short tune on the built-in speaker, and shows what the sound hardware said. It is the test for [`sdload/sound.h`](../sdload/sound.h), the
sound code that [GW-BASIC](../gwbasic) uses. **XD-N4800 only.**

**Status (2026-12-24): works on an XD-N4800.** All five checks passed: the chip took all 52 settings, 16,000 samples a second, and the sound never ran dry. Volume A was
the best of the three, so `sound.h` now uses it unless a program sets `snd_vol`.

![SNDTEST after its checks](preview.png)

## Try it

1. Copy `SNDTEST.BIN` and `SNDTEST.BIG` from [`card/HOMEBREW/`](card/HOMEBREW) to `\HOMEBREW\` on the card.
2. Unplug any earphones, start SNDTEST from the Homebrew Launcher, and listen for about 15 seconds.
3. You should hear three rising beeps at three volumes, A, B and C, and then the start of "Twinkle, Twinkle" while stripes run across the screen.
4. Photograph the screen. Note which volume is best, and whether the tune was smooth.
5. Press 訳/決定 (KETTEI) to go back to the launcher.

**If it freezes,** press RESET, or take the batteries out for a minute. It writes nothing to the flash or the card. Settings changed since the last power-off could be
lost.

| On the screen | What it means |
|---|---|
| 1 | how many of the 52 settings the sound chip said it got. Fewer means that it isn't powered or isn't at the address we expect |
| 2 | samples played in a second. Another number means that the clocks differ, and all notes would be too high or too low |
| 3 | how often the OS's timer brings new samples |
| 4 | how often the sound ran dry while the screen was busy. Each time is a click |
| 5 | whether all the hardware settings are as they were before |
| bottom lines | details for us |

## How sound works on this unit

Read in the XD-N4800's own firmware (C468). The addresses are in [`sdload/sound.h`](../sdload/sound.h).

- The sound chip is of the AK464x family, on the I2C bus at address `0x12`. Two port bits switch its power. The OS sends it 52 settings to start and 5 to stop.
- Samples go to it through port A of the processor's FSI block, 16,000 a second. The OS feeds that port from a signal processor. We feed it from the
  main processor, which was first shown to work on the XD-A4800 by
  [jisho-maniac/exword-audio-sample](https://github.com/jisho-maniac/exword-audio-sample) (GPL-2.0; no code was taken from it).
- **One difference from that example matters here.** It switches pins on port U to sound. On the XD-N4800 the OS uses those pins for something else, and sound
  goes through port A, so this code leaves port U's pin functions alone.
- The port holds 128 samples, 8 ms. One of the OS's own timers tops it up every 4 ms, so sound goes on while a program draws.

`sound.h` calls the firmware's functions where they are in the ROM, after checking that they are there. On other firmware it does nothing.

## Build and test

`./build.sh` needs `gcc-sh-elf`, `binutils-sh-elf` and `python3`. `tests/run.sh path/to/C468_NOR.BIN` runs SNDTEST in the emulator of `../gwbasic/tests`: normally, with
a chip that doesn't answer, with no timer to spare and with a free timer. It then measures the pitch, length and loudness of every note.
