# SOUND folder sample

A copy of an EX-word `SOUND` folder, the format the dictionary uses for user audio in internal memory
(`\\drv0\SOUND\`). It was shared as `SOUND.zip` together with the community leads in
[`../../FUTURE_DIRECTIONS.md`](../../FUTURE_DIRECTIONS.md). We have only looked at it. Nothing here has been run
or decoded, and it hasn't been tried on a unit yet.

| File | Size | What it looks like |
|---|---|---|
| `SOUND/sound.inf` | 180 B | **Plain** index: `YAMERO` at 0x00 (folder name), `Yamero` at 0x30 (display title), `00 00 00 03` at 0xB0 (a count or type field, meaning unknown) |
| `SOUND/YAMERO/playlist.htm` | 58 B | Scrambled. Probably the 16-byte transfer XOR libexword removes from `.htm` files (not checked) |
| `SOUND/YAMERO/yamero.id2` | 987,291 B | Scrambled audio: entropy 8.0 bits/byte, no MP3 frame header at the start. Probably a converted MP3 track (roughly a minute at 128 kbit/s). `file` mislabels it as m68k COFF; ignore that |

SHA-256:
```
95ac8b33cbea9d3509ba0085aa811d092a9acf0a7001b9e15f41346186cc44cd  SOUND/sound.inf
b018eca20e927deb8dad60c68722579f7d661c8231a981b3bda20d7d51df8d26  SOUND/YAMERO/playlist.htm
feae8acff232f810aff4a2f516e7d5c0ed1a0b5c742eef58aa657c8f179279b8  SOUND/YAMERO/yamero.id2
```

## Why it's interesting

- The firmware checks for `\\drv0\SOUND\sound.inf` when it works out used space (see
  `XD-A4800/NOR_findings/addin_loader_RE.md`), so this is a format the OS already knows.
- The tip from the community: copy audio straight into internal memory (USB / EXPLR) in this layout and let the
  built-in player handle it, instead of writing a sound driver (DCC). See *Audio* in `FUTURE_DIRECTIONS.md`.
- `SOUND` is an UPPERCASE folder, so libexword can reach it over USB (only the lowercase `\\drv0` folders were
  blocked).

## Possible next steps (not started)

1. Copy this folder to a spare unit's internal memory with libexword and see whether the track plays.
2. Work out the `.id2` scrambling, e.g. try the libexword transfer XOR with the unit's key, or compare against an
   MP3 converted by Casio's own PC software.
