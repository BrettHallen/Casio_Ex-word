# XD-U6000 (DATAPLUS 8)

Prep notes from 2026-12-26, before the unit arrived. **Nothing here has been checked on a real XD-U6000.** Each point is marked
as published, or as our inference. The general flow is in [`REPRODUCTION_GUIDE.md`](../REPRODUCTION_GUIDE.md).

## Do not do these yet

- **Don't run our `UPDADN*.BIN` files** (NOR_Dumper, NOR_Dumper3, NOR_Probe, NOR_Patch), and don't use the `header_variants` card.
  That card includes a `CY60x` header (`UPDADNE.BIN`), so a DATAPLUS 8 unit may well accept it. The payload loads at
  `0x8C18FF80` and reads flash at `0x80000000`. On DATAPLUS 9 the first address is inside the running OS and the second is unmapped.
- **Don't install Gnuboy EX, HELLO, NDUMP or SDLDR**, and don't add an `infodp8.htm` to an existing add-in to make it load.
  A brain-hackers maintainer reports that users bricked DATAPLUS 8 units that way with Gnuboy EX, with no known recovery [1].
- **Don't choose anything under RESET, FORMAT, ERASE or UPDATE in the Test Menu.** RESET is reported to act at once [2].

## What is known

| Item | Finding | Basis |
|---|---|---|
| Public firmware dump | None found for any XD-U model. dictdump stops at the XD-D generation (CY4xx) [3] | Checked its file list |
| Model code | XD-U6000 not listed anywhere we looked. One DATAPLUS 8 unit is `CY606`; its retail model isn't stated [2] | Published |
| Processor | Very likely SH-4A, big-endian. DATAPLUS 7 (ours), 9 [4] and 10 [5] all are. Exact chip unknown | Inference |
| Boot flash | **Unknown, and the key question.** DATAPLUS 7 runs its OS from 32 MB NOR. DATAPLUS 9 has no NOR and copies the OS from NAND to RAM [4] | DP8 itself not documented |
| PVOS | Unknown. DATAPLUS 7 is 7.00/7.10 (our dump), DATAPLUS 9 contains `CASIOPVOS800U` [4] | - |
| Addresses | "Framebuffer and whatnot" addresses differ from DATAPLUS 5/6 [1], which hints at the DATAPLUS 9 layout | Published, second hand |
| Screen, slots | Series: 528x320 main, 240x96 small touch panel, two microSD slots, Micro USB, about 100 MB internal [6] | Published for the January 2014 models; that article doesn't list the XD-U6000 |

## What carries over

| Piece | On DATAPLUS 8 |
|---|---|
| libexword (our fork) | Likely. DATAPLUS 9 uses the same USB ID (07cf:6101), and needed the same `_crypt` fix we already have |
| Add-in format and OS calls through `*(0x74000000)` | Likely. The same on DATAPLUS 9 and 10 |
| Test Menu OS UPDATE (`UPDADN2.BIN` / `UPDADN3.BIN`) | The menu entry exists on CY606 [2]. The header text, probably `CY60x`, is a guess |
| NOR_Dumper3, NOR_Probe, NDUMP | Only if the unit has NOR at `0x80000000`. Otherwise they can't work |
| NOR_Patch | No, not without a dump. If the unit boots from NAND the whole approach has to be replaced |
| Homebrew programs | Re-check every fixed address first |

## When the unit lands

1. Photograph the Model popup (code, BIOS, OS, APL and DATA versions). Combo on our other units: hold 戻る/リスト + ▲▲ページ送り + 電源
   for about 5 seconds. Not confirmed on DATAPLUS 8.
2. Connect over USB and run only `model`, `capacity` and `list` in `exword`. No `dict reset` and no `dict install`.
3. In the Test Menu, photograph VERSION and the FLASH UTILITIES list, without choosing anything in that list. Our XD-N4800 firmware has the texts
   `NOR FLASH CFI INFORMATION` and `5.NOR FLASH OUT`. If the XD-U6000 shows something similar, it probably has NOR.
4. Only then build a small read-only DATAPLUS 8 probe add-in. It must never touch `0x80000000` or the old screen buffer at `0xAC200000`, and must return -2.
   It should report where `*(0x74000000)` points. On CY700 that is `0x8C417078`, in RAM.
   Even this carries some risk, because there is no recovery image for DATAPLUS 8.
5. If the OS is in RAM, copy that RAM to the card for study. That is not a full flash backup and can't restore a dead unit.

## Sources

1. brain-hackers/exword-template, issue 1: https://github.com/brain-hackers/exword-template/issues/1
2. Brain Hackers wiki, Test Menu functions on a DATAPLUS 8 (CY606): https://scrapbox.io/brain-hackers/EX-word_%E3%83%86%E3%82%B9%E3%83%88%E3%83%A2%E3%83%BC%E3%83%89%E3%81%AE%E6%A9%9F%E8%83%BD%E4%B8%80%E8%A6%A7
3. https://github.com/dictdump/dictdump
4. DATAPLUS 9 (XD-K4800, CY700) notes: https://github.com/SMB-Chan/DOOM-DP9/blob/HEAD/docs/PLATFORM.md
5. DATAPLUS 10 (CY761/CY762) Linux port: https://github.com/kuroma6666/exword-dp10-linux
6. PC Watch, 15 January 2014: https://pc.watch.impress.co.jp/docs/news/630872.html

The "new-generation EX-word modding" series (新世代EX-word改造記, https://blog.soyaakinohara.net/2026/07/28/%E6%96%B0%E4%B8%96%E4%BB%A3ex-word%E6%94%B9%E9%80%A0%E8%A8%98%E3%81%9D%E3%81%AE1-%E4%BB%95%E6%A7%98%E7%B7%A8/)
is **not relevant here**: it covers the XD-SR/SX and later ARM models (i.MX 7ULP) and says it excludes DATAPLUS.

See also [`XD-U7700`](../XD-U7700/README.md), the Russian model of the same generation.
