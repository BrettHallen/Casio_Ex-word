# XD-A4800 (CY104) NOR memory map

Image: `C104_NOR.BIN`, 32 MiB (0x02000000)
SHA-256: `cb4be1829f6c770cd2206a0adda033edd29718657c37e4def643f68e571b67c2`
CPU: SuperH **SH-4, big-endian**. OS: **PVOS 600**.
Flash: **Spansion S29GL256P**, 256 uniform 128 KB erase sectors, 32-byte write buffer, AMD command set on a
16-bit bus (unlock at base+0xAAA / base+0x554). Chip ID and CFI read by `NOR_Probe/`.

The whole image maps at virtual **0x80000000**:

> **NOR offset = virtual address − 0x80000000**

Load in Ghidra as `SuperH4:BE:32:default`, image base `0x80000000`, Raw Binary. Pointers in the image are
big-endian `0x80xxxxxx`. Every row was checked against the bytes of this dump (headers parsed, code regions
disassembled, strings and tables matched).

## Container layout ("CASIODICS04" records)

| NOR offset | Record | Meaning |
|-----------:|--------|---------|
| `0x0001FF80` | `…04R C104` | **Root** header. Magic `0x55AAAA55`, total size `0x02000000`. The BIOS checks it (plus a 126-byte sum) at boot and drops into OS-update mode if it fails. |
| `0x00020000` | `…04B C104` | **Base system** image. Runs at `0x80020080`, size `0x23A8FC` (ends `0x25A97C`), pointer to the A image at `0x260000`, dates 2009/12/21 and 2010/02/17. Holds the PVOS 600 kernel, Test Menu and NOR flash driver. |
| `0x00260000` | `…04A C104` | **Application** layer, tag `SH-NEW`, version `2.2.0`: Library, info*.htm parser, plugin launcher. |
| `0x0045FF80` | `…04A L100` | Record header (`SH`) directly before the `sys0` file-system contents. |

## Region map (NOR offsets)

| Start | End (approx) | Name | Contents |
|------:|------:|------|----------|
| `0x000000` | `0x020000` | `bios` | **BIOS. Never write.** Reset vectors; R-header check `0x80000186`; boot decision `0x800007F0` (update mode if R header bad or retained flag `0xFD800420 == 0xCA04`); SD/USB OS-update mode `0x80006AE2` (loads `UPDADN?.BIN`); SD + FAT driver `0x8000C3A0…`. |
| `0x01FF80` | `0x020000` | `hdr_R_container` | Root header (inside the BIOS sectors). |
| `0x020000` | `0x25A97C` | `image_B_base` | Base system (see above). |
| `0x085D24` | `0x086330` | `flash_driver_blob` | Casio's NOR driver (reset, status, read ID, chip/sector erase, program variants). Copied to RAM `0x8C003000` before use; Test Menu write dispatcher at `0x800795AE`. |
| `0x1380EC` | — | — | `CASIODICSPATCH01` marker. |
| `0x13DC34` | — | `pvos600_marker` | `CASIOPVOS600` / `PVOS60-VALIDAREA`. |
| `0x260000` | `0x39F6BE` | `image_A_app` | Application layer: all `FUN_802xxxxx` code. |
| `0x354C00` | `0x358000` | `app_string_tables` | Attribute keyword tables, `.ter`/`.inf` names, `kaiso.d01`/`song.d01` paths. |
| `0x366F00` | `0x367700` | `app_filename_tables` | `info*.htm` names (incl. `infodp5.htm`/`infogt5.htm`), auth `.inf` names, `\\sys0\sys_bin\modelcfg.bin`, `\\sys0\sys_bin\` + `.dca`. |
| `0x36B880` | `0x36BB10` | `official_id_table` | 82 official product IDs, 8 bytes each (`AS001` … `TS003`). |
| `0x36BB10` | `0x36BD7C` | `content_code_plugin_table` | 62 × `{u16 code; char name[8]}`: `0x000`–`0x421` → `dapNNN`, `0x1000` → `ds1000`. **No `0x700`.** |
| `0x390000` | `0x391C00` | `app_worldclock_tbl` | World-clock city/country names. |
| `0x45FF80` | `0x460000` | `hdr_A_L100` | Record header. |
| `0x460000` | `0xEA8000` | `sys0_filesystem` | Internal **sys0** file system: `modelcfg.bin` (`0x463000`), fonts, dictionary tables and **93 built-in plugins** (`cjNNNm`, `capNNN`, `dapNNN`, `ds1000`) as `.dca` files. Each plugin is a `CASIODICPLUGIN10` image like `hello.d01`: 8 KB-aligned, code at `0x70000000`, RAM at `0x74000000`. The span also holds a second `CASIOPVOS600` module (`0xB2955C`) and the UPDADN header strings (`0xAE5910`). |
| `0xE00000` | `0xE20000` | `sector_dap412` | One 128 KB erase sector containing `dap412.dca` (`0xE02000`, 96 KB). No built-in content uses any `dap###`; this is the NOR Patch target. |
| `0x1171FE0` | `0x1172000` | `ui_msg_resource` | SJIS UI messages; `0x1171FE0` = the「読み込み中です」("reading…") banner. |

## Runtime addresses (not in the image)

| Vaddr | Name | Meaning |
|------:|------|---------|
| `0x70000000` | `plugin_code_window` | The OS maps a plugin's NOR pages here. |
| `0x74000000` | `plugin_ram_window` | Plugin RAM (the header's load address). Reading it with nothing mapped faults → reset. |
| `0x8C003000` | `ram_flash_driver` | RAM copy of the NOR driver. |
| `0x8C008824` | `ram_flash_base_var` | Flash base pointer, set to `0xA0000000`. |
| `0x8C106076` | `ram_addin_id` | Parsed add-in `id` (13 xrefs). |
| `0x8C1060F8` | `ram_item_content_code` | Item content code from `dicapl=` or `addin=ON`; selects the plugin (5 xrefs). |
| `0x8C18FF80` / `0x8C190000` | `ram_updadn_load` / `_entry` | UPDADN module load / entry (Test Menu OS UPDATE). |
| `0xA4CF0000` | — | SDHI1 SD controller registers. |
| `0xFD800420` | `retained_update_flag` | `0xCA04` → BIOS boots into OS-update mode. |

See `exword_symbols.csv` / `.json` for every named routine and label, `addin_loader_RE.md` for the add-in
analysis and `firmware_patch_scoping.md` for the flash-write plan.
