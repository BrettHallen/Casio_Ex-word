# XD-A4800 NOR — annotated disassembly package

A reverse-engineering starter kit for the Casio EX-word **XD-A4800** (model code **CY104**)
firmware. It turns a raw 32 MiB NOR dump into a navigable, labelled Ghidra project: named
BIOS/OS routines, the region/memory map, and the add-in subsystem data structures — so other
EX-word hackers don't have to start from `FUN_80xxxxxx` nothing.

> **No Casio firmware is included or redistributed here.** This package is pure annotation
> (addresses, names, comments) keyed to one specific dump. You apply it to a dump **you made
> from your own device.** Nothing works without your own `C104_NOR.BIN`.

## What's in here

| File | What it is |
|------|-----------|
| `MEMORY_MAP.md` | The container layout + region map (prose). |
| `exword_symbols.csv` | Every named routine / data label: `vaddr, kind, name, src, comment`. Human- and tool-readable. |
| `exword_symbols.json` | Same data, structured (regions + symbols + add-in whitelist), the input for the Ghidra script. |
| `Apply_Exword_A4800_Annotations.py` | Ghidra script that checks your dump's SHA-256 and applies all of the above. |
| `addin_loader_RE.md` | The "why do homebrew add-ins bounce?" analysis: htm parser, plugin launcher, what's ruled out, open hypotheses. |
| `firmware_patch_scoping.md` | The flash-write route: Casio's NOR driver, recovery net, replacing the `dap412` plugin slot. |

## Target dump

```
file   C104_NOR.BIN
size   33554432 bytes (0x02000000)
sha256 cb4be1829f6c770cd2206a0adda033edd29718657c37e4def643f68e571b67c2
cpu    SuperH SH-4, big-endian
os     PVOS 600
flash  Spansion S29GL256P, 256 x 128 KB sectors
base   image maps at virtual 0x80000000  (NOR offset = vaddr - 0x80000000)
```

If your SHA-256 differs you likely have a different unit/OS revision. The script will warn
and let you continue, but addresses are only guaranteed for the hash above. Closely related
CY-series images (CY102/113/126 share the DP5 BIOS) will match the **BIOS** routines; the OS
addresses are CY104-specific.

## How to use (Ghidra 11.x)

1. **Import** your own `C104_NOR.BIN`:
   - Language: `SuperH4:BE:32:default`
   - Format: `Raw Binary`
   - Options → **Base Address `0x80000000`**
2. Let auto-analysis run (defaults are fine).
3. Copy this folder into one of your Ghidra script directories (or just note its path).
4. **Window → Script Manager → Manage Script Directories**, add this folder.
5. Run **`Apply_Exword_A4800_Annotations.py`** (category *Exword*). Keep
   `exword_symbols.json` next to it; if it's elsewhere the script will prompt.

The script will:
- verify `getExecutableSHA256()` against the expected hash (prompt on mismatch),
- drop a named bookmark + plate comment at each region start (the memory map),
- create/label each function and set a plate comment explaining it,
- label the data tables and RAM fields with EOL comments,
- summarise the add-in handling in a comment on `htm_attr_dispatch2`.

### Other tools

`exword_symbols.csv` is deliberately plain. For radare2/rizin:
`awk -F, 'NR>1{print "f sym."$3" @ "$1}' exword_symbols.csv > exword.r2` then `. exword.r2`.
For IDA, a short idapython loop over the CSV (`idc.set_name`, `idc.set_cmt`) does the same.

## Source legend (the `src` column)

- **B** — verified here by disassembling the SH-4 prologue at that address.
- **S** — verified here by matching the string/table at that address.
- **R** — carried from the earlier Ghidra decompile (`addin_loader_RE.md`) and cross-checked.

## Regenerating / extending

`gen_package.py` (kept with the working notes) is the single source of truth: edit the
`REGIONS` / `SYM` / `WHITELIST` tables and re-run to rebuild the CSV, JSON and Ghidra script.

## Current state of the add-in question (2026-12-20)

Homebrew add-ins are parsed correctly, and the firmware **does** have a dynamic plugin loader: items run
`CASIODICPLUGIN10` plugins from `\\sys0\sys_bin\<name>.dca`, the same format as `hello.d01`. Ruled out:
the official-ID whitelist (add-ins with IDs TS008, CF002 and SG005 bounced too) and the auth-file bitmask
(free-space accounting). Two hypotheses are open:

- **H1:** `dicapl="700"` maps to no plugin, because the content-code table has no `0x700` (verified in the dump).
- **H2:** the plugin loads but a syscall fails (returns −2) and it exits at once.

The BARE700 and HL412 device tests decide between them. Details in `addin_loader_RE.md`.
