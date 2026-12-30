# NDUMP for DATAPLUS 4, with a progress display

An add-in that copies the unit's 16 MB NOR flash (the firmware) to a file, for the XD-SP4850 and other DATAPLUS 4 units
(`CASIODICS03`). [`../ndump`](../ndump) is the one for DATAPLUS 5 and up and doesn't run here.

![Emulator](preview.png)

**Status (2026-12-31): v1.4 runs on the XD-SP4850, progress display included.** v1.5 only changes the ending: it now waits for
a key, like `../ndump`. That part is emulator only so far. In the emulator the dumps of the XD-SP9500 (L823) and
XD-SF6200 (L850) firmware come out identical to the originals.

It writes `<model>_NOR.BIN` (`L831_NOR.BIN` on the XD-SP4850) to the storage it is installed on, **replacing an earlier dump
of the same name**, then reads the file back and compares it with the flash. If writing straight from flash fails or the file
is wrong, it starts again and copies through RAM. If that fails too, it shows the error and deletes the file. The messages are
also saved as `<model>_LOG.TXT`. The flash is only read.

## Use
It has the same ID as the other NDUMPs, so remove that first. Start `exword` from this folder:

    connect
    dict auth <username>
    dict remove NDUMP
    dict install NDUMP
    exit

On the unit, open **NOR Dumper v1.5 (DP4, progress)** in the Library, wait for "Done" and press any key (it closes by
itself after 5 minutes). Then connect again and `get L831_NOR.BIN` (16777216 bytes).

## Build and test
`./build.sh` builds `NDUMP/ndump.d01`. `tests/run.sh NOR.BIN` runs it in an SH-3 emulator against a 16 MB dump, including the
failures.
