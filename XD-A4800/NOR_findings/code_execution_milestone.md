# Milestone: own code runs on the XD-A4800, loaded from the SD card (2026-12-20)

Unit: XD-A4800 (CY104, BIOS 01.00 2009/12/21, OS 01.01, PVOS 600). Backup: `XD-A4800/NOR/C104_NOR.BIN` (sha256 cb4be182…).

## What works
1. **NOR_Patch** rewrote one 128 KB flash sector (0x4A0000), replacing the built-in plugin `cj136m.dca`
   (NOR 0x4A8000, used only by the built-in dictionary **類語例解辞典**, menu 国語系 [F]). The original sector is saved
   in `NOR_Patch/logs/cj136m/` and can be put back byte-exact with `make_restore.py --target cj136m`.
2. Opening 類語例解辞典 now runs our plugin. BARE (colour bars), then PROBE2 (entry-state dump), then **SDLOAD** all ran.
3. **SDLOAD** opens `\\crd0\SDBOOT.BIN` with the OS's own file calls, copies it to 0x74000800 and runs it.
   HELLOSD ("HELLO FROM THE SD CARD!") ran and returned to the menu. New programs now only need a new SDBOOT.BIN on the card.

## Plugin ABI (measured on hardware with PROBE2, plus static RE)
- Plugin file is mapped at 0x70000000 and called at 0x70000080. Header: "CASIODICPLUGIN10", name @0x10, `*(u16*)(hdr+0x22)==0`,
  "L000" @0x28, 0x70000000 @0x2C, RAM window 0x74000000 @0x30, RAM size 0x8000 @0x34.
- At entry: r4 = 0x8C0D4F54, `*r4 = 2` (start event; the template treats 1 as the exit phase), PR = 0x802D5022 (OS plugin caller),
  SP = 0x8C1FFFDC, **SR = 0x40000000 (privileged mode, interrupts enabled)**, VBR = 0x80023F00.
- Return -2 = clean exit back to the menu.
- `[0x74000000]` = 0x803073C8 = syscall dispatcher (`shll2 r0; mov.l @(r0,table); jmp`), table at **0x80376B2C (436 entries)**.
  Numbering matches brijohn/libdataplus. File API: 0x37 open(path, 1=read) → 0x802B316E (the OS's own file open), 0x38 close → 0x802B328C,
  0x3A size → 0x802B340C, 0x3C read(fd, buf, n) → 0x802B34D4. The SD card is `\\crd0\`.
- CPU is SH-4A (SYNCO, OCBWB, ICBI all work). Code loaded into RAM needs an `ocbwb` + `icbi` per 32-byte line before it's run.
- Built-in plugins run an event loop on `*r4` (code → handler table; an unknown code returns -2).

## Why homebrew add-ins (HELLO, NDIAG, BR700, HL412) still bounce
- BR700 (dicapl=700 with a no-syscall payload) bounced instantly, so the add-in's code never runs. **Syscalls are not the cause.**
- dicapl is resolved through a fixed table at NOR 0x36BB10, which has no 0x700 entry (patch thread).
- HL412 still bounced with `dap412.dca` patched, so the add-in path never reaches plugin selection on this unit.
  The gate sits earlier and hasn't been found yet. It no longer matters for running code, because built-in plugin slots work.

## Sources
`NOR_Patch/` (patcher, logs) and `homebrew/sdload/` (SDLOAD). HELLOSD and the MAPPERs are in `_archive/NOR_Patch/sdload/`. The BARE and PROBE2 test plugins are in `_archive/NOR_Patch/` (bare/, bare2/). No Casio firmware bytes are included.
