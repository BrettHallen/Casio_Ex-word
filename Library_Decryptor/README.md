# Library_Decryptor: native `exword_decrypt` for macOS and Linux

This tool replaces `exword_decrypt.exe` from
[brijohn/exword_tools](https://github.com/brijohn/exword_tools). That tool ran
only on Windows (or under Wine) because it wrapped Casio's closed
`MDSR2.dll`. This version is plain C99 and needs no DLL and no Wine.

It decrypts the files of an **unpacked CASIO EX-word add-on dictionary**: the
files that LibraryInstaller (or `unshield`) pulls out of an add-on's
InstallShield CAB.

## Build

```sh
cd Library_Decryptor
mv Makefile.dist Makefile   # first time only (see note below)
make            # builds ./exword_decrypt
make test       # checks the cipher against vectors made with the real MDSR2.dll
sudo make install   # optional: copies the tool to /usr/local/bin
```

No `make`? Run `sh build.sh` instead. (The Makefile ships as `Makefile.dist`
because it couldn't be written into the repo remotely. Rename it once.)

You only need a C compiler: Xcode Command Line Tools (`xcode-select --install`)
on macOS, or `build-essential` on Debian/Ubuntu. It builds cleanly on Apple
Silicon and x86-64.

## Usage

```sh
# Decrypt every file in an unpacked dictionary folder IN PLACE
# (this is exactly what exword_decrypt.exe did):
exword_decrypt ExwordLib.bin ~/Library/Application\ Support/exword/ja/GXXXX/

# Safer: write decrypted copies to another folder
exword_decrypt -o decrypted/ ExwordLib.bin GXXXX/

# Dry run
exword_decrypt -n ExwordLib.bin GXXXX/

# Show the dictionary's 32-byte file key
exword_decrypt -K ExwordLib.bin

# Re-encrypt (for example, after editing)
exword_decrypt -e -o reencrypted/ ExwordLib.bin decrypted/*
```

`ExwordLib.bin` is the 32-byte key file in the add-on's CAB. Its file group
is named `<Japanese "user">User1 XXXXX` (no `DB` suffix). The dictionary's
data files are in the `... XXXXX DB` group. Only regular files directly
inside the folder are processed, like the original tool, and hidden files
(`.DS_Store`) are skipped.

> In-place mode overwrites files. Running it twice on the same folder
> scrambles the data again, so keep a copy or use `-o`.

## How the encryption works

Recovered from `MDSR2.dll` in Casio's EX-word Library 3.30 installer.

1. **Two layers of keys.** `ExwordLib.bin` is decrypted with the fixed
   master key `"1357913564208642"`. That gives a 32-byte file key, and each
   data file is decrypted with it as one whole buffer.
2. **The cipher is Casio's own design**, not a standard algorithm:
   - A chaotic 2-D map, a rotate-and-scale iteration similar to the Ikeda
     map, does all its arithmetic in the DLL's homemade software floating
     point. That arithmetic truncates and is not IEEE-754, and `sin`/`cos`
     use a 256-entry lookup table. The port reproduces these routines bit for
     bit, because the keystream depends on every quirk.
   - The key schedule seeds the map with the key bytes, runs it
     `sum(key) & 0xff` times, and keeps the next 16 outputs.
   - For each operation, the map is re-seeded from the schedule plus a 16-byte
     IV (the first 16 bytes of the key). Each run of four iterations gives
     24 keystream bytes.
   - Each 24-byte block is chained with a running byte sum, XORed with the
     keystream, and has its bytes permuted. The permutation comes from an
     LCG seeded with key bytes 4–7. A short final block uses the same
     permutation restricted to its length.
3. The output is the same length as the input, with no padding and no header.

This is a different layer from libexword's `dict decrypt`, which removes the
simple 16-byte XOR that the device applies to `.htm/.bmp/.txt` files during
transfer.

## Verification

- The port was checked against the original `MDSR2.dll`, run in a CPU
  emulator (Unicorn):
  - 20,000 random inputs for each software-float routine (add, mul, sin, cos)
  - 600 full encrypt/decrypt runs with key lengths 1–300 and data lengths
    1–5000, including partial final blocks
  - 0 mismatches
- `make test` runs a small set of those vectors.
- End to end: files encrypted by the DLL with a key wrapped in an
  `ExwordLib.bin` come back byte-identical through `exword_decrypt`.
- It hasn't yet been run on a real Casio add-on CAB. That's the next thing
  to try.

## Files

| File | Purpose |
|---|---|
| `mdsr.c`, `mdsr.h` | The cipher: `mdsr_init`, `mdsr_encrypt`, `mdsr_decrypt` |
| `mdsr_table.h` | The 256-entry sine table the cipher depends on |
| `exword_decrypt.c` | Command-line tool |
| `test_mdsr.c`, `test_vectors.h` | Known-answer tests |
| `Makefile.dist` | Build, test, install (rename to `Makefile`) |
| `build.sh` | Build and test without make |

`MDSR2.dll` itself isn't needed and isn't included. If you want to compare
against it, it's inside Casio's official EX-word Library installer
(`EX-wordLibrary0330_0260.EXE` from support.casio.jp).
