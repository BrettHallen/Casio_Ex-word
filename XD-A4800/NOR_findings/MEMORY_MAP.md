# XD-A4800 (CY104) NOR memory map

Image: `C104_NOR.BIN`, 32 MiB (0x02000000)
SHA-256: `cb4be1829f6c770cd2206a0adda033edd29718657c37e4def643f68e571b67c2`
CPU: SuperH **SH-4, big-endian**. The whole image maps at virtual **0x80000000**, so

> **NOR offset = virtual address − 0x80000000**

(e.g. OS function `0x80270b7a` lives at NOR file offset `0x270b7a`). Pointers stored in
the image are big-endian `0x80xxxxxx`. Load in Ghidra as `SuperH4:BE:32:default`, image
base `0x80000000`, Raw Binary.

All rows below were re-verified against the bytes of this exact dump (Dec 2026): container
headers parsed, code regions confirmed to disassemble as SH-4, string/table regions matched.

## Container layout (Casio "CASIODICS04" format)

The image is a Casio firmware container. Four `CASIODICS04` records plus patch/plugin blocks:

| NOR offset | Record | Meaning |
|-----------:|--------|---------|
| `0x0001FF80` | `…04R C104` | **R**oot/container descriptor. Magic `0x55AAAA55`, total size `0x02000000`. |
| `0x00020000` | `…04B C104` | **B**ios package. Header points at OS `0x260000`; BIOS build date `2009/12/21`, matches CY102. |
| `0x00260000` | `…04A C104` | **A**pplication / OS image, tag `SH-NEW`, version `2.2.0`. The main OS. |
| `0x0045FF80` | `…04A L100` | Secondary **A** blob (`SH`), a second application record. |

## Region map (NOR offsets)

| Start | End (approx) | Name | Contents |
|------:|------:|------|----------|
| `0x000000` | `0x001D43` | `boot_vectors` | SH-4 reset / early-boot vectors. |
| `0x003000` | `0x015700` | `bios_code` | **BIOS/boot ROM code.** SD host + FAT driver and raw block I/O live here (see routine table). |
| `0x015104` | — | — | String `CASIO CY10x ADDIN MODULE FOR RELEASE ROM` (first copy). |
| `0x01FF80` | `0x020000` | `hdr_R_container` | Root container header. |
| `0x020000` | `0x138000` | `region_B_bios_pkg` | BIOS package body. |
| `0x138000` | `0x260000` | `region_patch_plugin` | `CASIODICSPATCH01` @`0x1380EC`, first `CASIODICPLUGIN10` @`0x138CE4`, `CASIOPVOS600` @`0x13DC34`, 2nd ADDIN-loader stub @`0x13DB54`. |
| `0x260000` | `0x39F6BE` | `region_A_os` | **Main OS.** All `FUN_802xxxxx` code and the OS data tables below. |
| `0x354C00` | `0x358000` | `os_string_tables` | Keyword/attribute tables, `.ter`/`.inf` filenames, `kaiso.d01`/`song.d01` paths, attr key string. |
| `0x366F00` | `0x367500` | `os_filename_tables` | `info*.htm` name table (incl. `infodp5.htm`/`infogt5.htm`), auth `.inf` name table. |
| `0x390000` | `0x391C00` | `os_worldclock_tbl` | World-clock city/country names (Dublin, Kabul, Anchorage …). |
| `0x45FF80` | `0x468000` | `hdr_A_L100` | Secondary `A L100 SH` header. |
| `0x468000` | `0x~EA8000` | `region_dic_plugins` | ~200 `CASIODICPLUGIN10` blocks tagged `cjNNNm` — dictionary-engine / font / content plugin modules. |
| `0xAE5910` | `0xAE6000` | `updadn_loader_area` | Test-Menu **SD OS-UPDATE / UPDADN** loader: expects `CASIO CY10x ADDIN…`; load `0x8C18FF80`, entry `0x8C190000`. |
| `0xB2955C` | — | `pvos600_module` | Second `CASIOPVOS600` module. |
| `0x1171FE0` | `0x1172000` | `ui_msg_resource` | SJIS UI message blob. `0x1171FE0` = the「読み込み中です」("reading…") banner. |

## Runtime (RAM, not in the image)

| Vaddr | Name | Meaning |
|------:|------|---------|
| `0x8C106076` | `ram_addin_id` | Parsed add-in `id`; compared to the official-code whitelist (13 xrefs). |
| `0x8C1060F8` | `ram_addin_content_type` | Content type set by the add-in handler; read only by the Library-list builder (5 xrefs). |
| `0x8C18FF80` / `0x8C190000` | `ram_updadn_load` / `_entry` | UPDADN module load / entry (Test-Menu OS-UPDATE). |
| `0x74000000` | `addin_exec_window` | Add-in / MMU execution window; reading it with no add-in mapped faults → reset. |
| `0xA4CF0000` | — | SDHI1 controller (hardware register block used by the BIOS SD driver). |

See `exword_symbols.csv` / `.json` for the full routine and data-label list, and
`addin_loader_RE.md` for the add-in-launch analysis.
