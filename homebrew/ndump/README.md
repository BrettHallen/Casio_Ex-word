# NDUMP with a progress display

An add-in that copies the unit's NOR flash (the firmware) to a file, like the stock NDUMP, but shows what it is doing:
percentage, MB written, a bar, elapsed time and an estimate of the time left. At the end it says whether the dump
worked and waits for a key. The stock one shows nothing at all.

![NDUMP at 50% (emulator)](preview.png)

**Status (2026-12-25): works on the XD-N4800**, where the 32 MB dump to internal memory took 29 seconds and finished with "Done". That
file hasn't been compared with the earlier dump yet. In the emulator the dumps of the XD-N4800 and XD-A4800 flash come out
identical to the originals. Not yet run on other models.

**Not for DATAPLUS 4** (XD-SP4850, XD-SF4800): it quits straight away there. The descriptors are for DATAPLUS 5 and up, and the
screen code uses the colour LCD controller and an SH-4A-only instruction. Use [`../ndump_dp4`](../ndump_dp4) instead.

It is based on NOR Dumper v1.2 from [dictscript](https://github.com/dictscript/dictscript). The file has the same name and
place: `<model>_NOR.BIN` (`C468_NOR.BIN` on the XD-N4800) on the storage the add-in is installed on. It only reads the flash, and
the only file it touches is the dump, **replacing an earlier dump of the same name**. If something goes wrong it says
what, and deletes the incomplete file.

## Use
It has the same ID as the stock NDUMP, so remove that first if it is installed. Start `exword` from this folder:

    connect
    dict auth <username>
    dict remove NDUMP          # only if NDUMP is already installed
    dict install NDUMP
    exit

On the unit, open **NOR Dumper v1.3 (progress)** in the Library and wait for "Done". Then connect again:

    connect
    list                       # expect <model>_NOR.BIN, 33554432 bytes for a 32 MB flash
    get C468_NOR.BIN
    exit

The descriptors (`infodp5.htm`, `infogt5.htm`) are for DATAPLUS 5 to 7. The screen code is known to work on the XD-A4800 and
XD-N4800. The stock version in `../../XD-N4800/addin/NDUMP` is unchanged.

## Build and test
`./build.sh` builds `NDUMP/ndump.d01`. `tests/run.sh NOR.BIN` runs it in an emulator against a dump, including the failures
(storage full, file can't be created, and so on).
