# Homebrew on DATAPLUS 5–7 that bounce: why, and a working route (XD-A4800 / CY104)

*Draft reply for the brain-hackers add-in discussion. Factual summary of what we found and got working on an
XD-A4800 (CY104, DATAPLUS 5, PVOS 6.00). Reproduced on XD-B6800 (CY163) and XD-D4850 (CY425) too — same bounce.*

## Why the add-in route bounces on these units

The symptom is the one reported here: a homebrew `.d01` installs and lists in the Library, but launching it flashes
「読み込み中です」 and returns immediately. On the XD-A4800 the cause is in the OS launcher, not the add-in:

- When an item launches, the OS (`0x8026E3EC`) resolves which plugin to run. For an add-in it takes the item's
  **content code** and looks it up in a table at NOR `0x36BB10` (u16 code → plugin name). `0x412` → `dap412`,
  `0x1000` → `ds1000`, etc. If the code isn't in the table it returns -1 and **nothing runs**.
- Every homebrew descriptor uses `dicapl="700"` → content code `0x700`, and **the table has no `0x700` entry**.
- The `addin="ON,…"` handler (`0x802721FA`) only assigns codes `0x401…` for a hard-coded list of official product
  IDs, and it **never stores or opens the add-in's own `.d01` by filename**. So "drop a `.d01` + `addin=`" has nothing
  to load on this firmware generation.

Things we were able to **rule out** as the cause (all verified correct / not the gate):
- the descriptor **id whitelist** — repackaging with official ids TS008 / CF002 / SG005 bounced identically;
- the **auth bitmask** from `authinfo.inf`/`admini.inf`/… — that path is used for free-space accounting, not launch;
- **metadata / file naming / CRLF** (`infodp5.htm`/`infogt5.htm`) — the firmware's own parser accepts them;
- the **`.d01` format** — a homebrew `.d01` is byte-identical in structure to the built-in plugins
  (`CASIODICPLUGIN10`, `*(u16*)(hdr+0x22)==0`, code at `0x70000000`).

This matches what watamario15 described (immediate return = a check failed and the app never runs; "two types of
DATAPLUS 7"). The pointers from TheRainbowPhoenix (dynamic loading, the `hdr+0x22 == 0` / syscall-−2 checks) were
what led us to compare homebrew `.d01`s against the built-in plugins and then to the content-code table.

## A route that works: patch one unused built-in plugin slot

Built-in dictionaries resolve to built-in plugin files in the internal `sys0` filesystem, in that same `.d01`
format, and the OS maps them into the add-in execution window at `0x74000000`. So instead of fighting the add-in
launcher, we overwrite **one unused built-in plugin** in NOR with our own, and launch it by opening that dictionary.

- Chip: Spansion **S29GL256P** (32 MB, 256 × 128 KB uniform sectors), written with the OS's own flash driver.
- Slot used: **`cj136m`** (NOR `0x4A8000`, sector `0x4A0000`) — the plugin for 類語例解辞典, a single built-in
  dictionary. Patching erases **only that one 128 KB sector**; it never touches the BIOS, the OS or the boot path,
  and the original sector is saved to the SD card and read back before the erase. The unit still boots and the Test
  Menu still works if anything goes wrong.
- Into that slot we flash **SDLOAD**, a small plugin that loads `\crd0\SDBOOT.BIN` into the `0x74000000` window and
  runs it. After that, running a new program is just **copying a file to the SD card** — no reflashing.

On top of SDLOAD we built a **Homebrew Launcher** that lists `\crd0\HOMEBREW\*.BIN`, with cursor-key navigation, and
runs a program then returns to the list. Demos so far: a graphics demo (plasma / bouncing balls / starfield), SNAKE,
and a live key-code viewer.

## Bonus: owner-name password reveal + editor

Second-hand units often arrive with an owner name and a **4-digit owner-name password** set by the previous owner
(if forgotten, Casio's only official route is a paid repair). We found that password is held **in the clear in RAM**,
right after the live owner-name copy (name at `0x8C0F8F78`, the 4 ASCII digits at `0x8C0F8F93`). Two read-only /
safe homebrew tools came out of this:
- **WHOAMI** — shows the current owner name and 4-digit password.
- **NAMESET** — sets the owner name by writing the settings region directly (reads the new name from a text file on
  the card). Because it writes the raw bytes it bypasses the menu password, and it can set **spaces and lowercase**
  letters, which the built-in editor refuses.

## References (in this repo)
- `XD-A4800/NOR_findings/addin_loader_RE.md` — the launcher reverse-engineering.
- `XD-A4800/NOR_findings/code_execution_milestone.md` — the SDLOAD / first-code-run write-up.
- `XD-A4800/NOR_findings/firmware_patch_scoping.md` — the flash-write route and safety net.
- `XD-A4800/NOR_findings/owner_name.md` — owner-name storage, the password finding, WHOAMI/NAMESET.
- `NOR_Patch/` — the patcher. `homebrew/` — SDLOAD, the Homebrew Launcher and the tools.

*Hardware verified: XD-A4800 (CY104). Not yet tried on the DP6/DP7 variants that already run add-ins.*
