# Will SDLDR run on DATAPLUS 6?

Checked 2026-12-30 against the NOR dumps of the XD-B6800 (C163), XD-D5900MED (C419) and XD-D6100 (C423), compared with the
XD-A4800 (C104) and the XD-N4800 (C468), where SDLDR already works. **SDLDR itself has not been run on a DATAPLUS 6 unit yet.**

**Verdict: the existing `homebrew/SDLDR` and launcher should work unchanged on all three.** The one thing missing is the
screen-dimming support described below. The XD-D5900MED stays stock, so don't install it there.

## What SDLDR and the launcher depend on

| Dependency | C163 | C419 | C423 | Result |
|---|---|---|---|---|
| `infodp5.htm` / `infogt5.htm` names | yes | yes | yes | Found in the firmware, which also knows dp6 (and dp7 on the XD-D). No new files needed |
| `dicapl="700"` in the content-code table | no | no | no | **The XD-N4800 has no `0x700` entry either**, and SDLDR runs there. So a missing entry doesn't block add-ins |
| Function that builds the plugin path | `0x802D8036` | `0x803024EA` | `0x8030287A` | Same instructions as C468 (`0x8030B16A`). C104's (`0x802D8EA0`) differs |
| `CASIODICPLUGIN10` header check | `0x800467DE` | `0x80046FE6` | `0x80046FF6` | Same instructions as C468 |
| System call dispatcher | `0x80309BE0` | `0x80335C50` | `0x80336164` | SDLDR reads it from `0x74000000`, so nothing is hardcoded |
| System call table | `0x80367C00` | `0x80398A5C` | `0x80396FF4` | Same call numbers |
| `0x37` open | `0x802AF86E` | `0x802D6D86` | `0x802D6FF2` | C163 = C104 version, XD-D = C468 version |
| `0x38` close | `0x802AF934` | `0x802D6E16` | `0x802D7082` | Same job, code differs a little |
| `0x3A` size | `0x802AFB1A` | `0x802D6FC6` | `0x802D7232` | Same as both |
| `0x3C` read | `0x802AFBE0` | `0x802D7076` | `0x802D72E2` | C163 = C104 version, XD-D = C468 version |
| `0x3F` / `0x40` find first / next (launcher) | `0x802AF7E8` / `0x802AF83C` | `0x802D6D00` / `0x802D6D54` | `0x802D6F6C` / `0x802D6FC0` | Same as C468 |
| Main screen: `0xB4000000`, commands 2A/2B/2C, rows + 0x28 | `0x80036210` | `0x80037E5C` | `0x80037E6C` | The OS does it the same way on all five |
| Key tables (`KEYSC`, `0xA44B0000`) | `0x80121344`, `0x801213F8` | `0x8015AA0C`, `0x8015AAC0` | `0x8015AA70`, `0x8015AB24` | Cursor, page and 訳/決定 keys are the same bits as on C468 |
| Model-code check | none | none | none | SDLDR and the launcher don't look at the model |

"Same instructions" means identical after ignoring addresses, which differ in every firmware.

In an SH-4 emulator with each dump loaded, `sdldr.d01` loaded the launcher, listed programs, took a cursor key and returned
to the menu. The file calls and hardware were simulated, so this does not test Casio's own card code or the add-in launch.

The dumps are also evidence. Brett has used NDUMP on DATAPLUS 6, and it has the same descriptors, header and screen code as SDLDR.
What it doesn't cover is reading from the SD card.

## What would need changing

**Dimming (optional).** `homebrew/sdload/oswake.h` only knows C104 and C468. On DATAPLUS 6 its checks don't match, so it safely does
nothing, and the screen should dim after about a minute in the launcher. The matching routines are:

| | wake | first words | activity | first words |
|---|---|---|---|---|
| C163 | `0x8003FE62` | `4F22 B974 0009 2008` | `0x8003F0EE` | `4F22 D639 6060 C801` |
| C419 | `0x8003FA42` | `4F22 B932 0009 2008` | `0x8003EC4C` | `4F22 D63A 6060 C801` |
| C423 | `0x8003FA52` | `4F22 B932 0009 2008` | `0x8003EC5C` | `4F22 D63A 6060 C801` |

The event loop calls them as a pair, as on C104 and C468. Not run on hardware. Adding them means two lines per model in
`os_wake()`, then rebuilding the launcher and the programs that use it. `sdldr.d01` itself doesn't change.

**Programs.** WHOAMI, NAMESET and RSTNAME refuse to run on unknown firmware, and the programs marked "XD-N4800 only" in the main
README stay that way. SUBSCR still needs its first run on a DATAPLUS 6 unit.
