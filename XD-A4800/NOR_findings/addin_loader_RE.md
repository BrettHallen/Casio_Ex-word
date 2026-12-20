# Why add-ins bounce: NOR reverse-engineering findings

> **Update 2026-12-20:** parts of this are superseded. See `code_execution_milestone.md`: own code now runs from the SD card through a patched built-in plugin (cj136m), and the plugin ABI and syscall table have been measured on hardware.


Source: XD-A4800 `C104_NOR.BIN` (CY104, 32 MB, sha256 cb4be182…). OS: **PVOS 600**. CPU: SH-4 big-endian,
image mapped at 0x80000000. Flash: Spansion S29GL256P (256 × 128 KB sectors, from `NOR_Probe/`).
Addresses are virtual (NOR offset + 0x80000000).

> **Updated 2026-12-20.** The earlier "only built-in/official content can launch (Mechanism 3)" conclusion
> was wrong and is withdrawn. The ID whitelist and the auth bitmask are ruled out as the gate. Two
> hypotheses remain open until the **BARE700** and **HL412** device tests are run (see the end).

## What the firmware reads from an add-in (still correct)

Tracing the parser confirms the firmware reads an add-in's metadata exactly as our packages provide it:

- `infodp5.htm` → `dicapl`, `id`, `history`, `kjump`, terminated by `#switch;`
- `infogt5.htm` → `more_srch`, …, `addin="ON,<file>.d01"`, `jp_lang`, …

Call chain: `htm_line_reader` (0x80270b7a, 0x80-byte lines, stops at `#`) → `htm_attr_dispatch1`
(0x802716bc, keyword table 0x803552fc: gaiji, reference, title, **id**, …, **dicapl**, …) and
`htm_attr_dispatch2` (0x80271fc4, keyword table 0x8035534c: more_srch, …, **addin** = index 8, …).
File naming (DP5 `infodp5/infogt5`) and CRLF endings are firmware-confirmed correct.

## Ruled out

### The `addin=ON` ID whitelist is not the gate
`htm_attr_dispatch2` case 8 (`addin_on_handler`, 0x802721fa) checks the value starts with `ON`, then sets a
content code (0x401…) only for a hard-coded list of official IDs (TS006–013/015, CF002–010, SG005/013/019,
IW001/002, JT015, CI001–003, OB020). It never stores or opens the `.d01` file name.

**Device test:** the same add-in installed four times with `id` = HELLO, **TS008**, **CF002** and **SG005**
bounced identically. A whitelisted ID doesn't help, so this list isn't what stops homebrew.

### The auth-file bitmask is not a launch gate
`build_auth_presence_bitmask` (0x8026c604) probes `authinfo.inf`, `admini.inf`, `user.inf`, `cdauth.inf` and
`SOUND\sound.inf` (+0x1000 each). Following its result shows it feeds free-space accounting, not launching.

### "There is no generic loader" (old Mechanism 3) was wrong
The old note said the firmware only ever opens two hardcoded app `.d01`s (`kaiso.d01`, `song.d01`), so homebrew
could never run. Those two paths are real, but they belong to the separate built-in KAISO/SONG apps. Items are
actually launched through a **dynamic plugin loader**, which a brain-hackers contributor also confirmed (there
is no fixed "built-in programs only" table):

- The built-in plugins (93 files: `cjNNNm`, `capNNN`, `dapNNN`, `ds1000`) live in the internal `sys0` file
  system (NOR 0x460000–0xEA8000) as `\\sys0\sys_bin\<name>.dca`. They use **the same `CASIODICPLUGIN10`
  format as `hello.d01`**: code at 0x70000000, RAM at 0x74000000, 8 KB-aligned images.
- `launch_select_plugin` (0x8026e3ec) picks the plugin:
  1. If the item's record names a plugin, it uses that. Built-in dictionaries get theirs from
     `modelcfg.bin` (NOR 0x463000), e.g. `cj010` → `cap004`.
  2. Otherwise it looks up the item's **content code** in `content_code_plugin_table` (0x8036bb10,
     62 entries of `{u16 code; char name[8]}`) and opens `\\sys0\sys_bin\<name>.dca`.
  3. If the code isn't in the table it returns −1 and nothing runs.

## Open hypotheses (pending device tests)

**H1: the content-code table has no 0x700.** `dicapl="700"` (what every homebrew add-in uses) sets content
code 0x700. Verified against the dump: the table runs 0x000 … 0x421 plus 0x1000 and has **no 0x700 entry**,
while `0x412` → `dap412`. Under H1 a 700 add-in never gets a plugin to run, which would produce the instant bounce.

**H2: the plugin loads, then exits early.** The contributor names the loader's header checks:
`CASIODICPLUGIN10` magic, and `*(short*)(hdr+0x22) == 0`. Our `.d01`s pass both. They also name a
**syscall returning −2** as a common early-exit cause. Under H2 our code does get control, but a syscall
(e.g. a libdataplus call in HELLO) fails on this OS and the plugin returns at once, which looks the same on screen.

H1 and H2 also conflict a little: the table walk is static, and the contributor describes loading as dynamic.
Both could be true if something else maps code 0x700 at run time. That hasn't been found in the image.

### Tests that decide it
| Test | Package | If it… | Then |
|------|---------|--------|------|
| **BARE700** | `_archive/NOR_Dumper/addin_test/BR700` (`dicapl="700"`, a plugin that uses **no syscalls**) | shows colour bars / "ADD-IN 700 RAN" (or pauses ~10 s) | 700 add-ins **do** load → **H2** (syscalls were the problem) |
| | | bounces instantly | supports **H1** → run HL412 |
| **HL412** | `_archive/NOR_Patch/addin/HL412` (`dicapl="412"`, no `addin=`) | does anything other than the instant bounce | **H1 confirmed**: the code→plugin table is the gate |
| | | bounces instantly | H1 is wrong, so **don't patch**: re-trace `launch_select_plugin` |

If H1 is confirmed, the route is the one in `firmware_patch_scoping.md` / `NOR_Patch/`: replace the unused
built-in `dap412.dca` (NOR 0xE02000, inside the single 128 KB erase sector 0xE00000) with our own plugin and
launch it with `dicapl="412"`.

## Tooling
Ghidra 11.3.2, `SuperH4:BE:32:default`, base 0x80000000. All names above are applied by
`Apply_Exword_A4800_Annotations.py` from `exword_symbols.json`.
