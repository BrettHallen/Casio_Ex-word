# Why add-ins bounce — NOR reverse-engineering findings

Source: XD-A4800 `C104_NOR.BIN` (CY104, 32 MB, sha256 cb4be182…), analysed in Ghidra 11.3.2.
Processor: **SuperH SH-4, big-endian**, image mapped at **0x80000000** (OS region at NOR 0x260000).

## The add-in descriptor the firmware actually reads

Confirmed by tracing the parser, the firmware reads an add-in's metadata exactly as Brett's
packages provide it:

- `infodp5.htm` → `dicapl`, `id`, `history`, `kjump`, terminated by `#switch;`
- `infogt5.htm` → `more_srch`, …, **`addin="ON,<file>.d01"`**, `jp_lang`, …

Parser call chain:
- `FUN_80270b7a` — reads the .htm line by line (0x80 bytes/line), stops at `#`.
- `FUN_802716bc` — attribute dispatcher #1, keyword table @0x803552fc
  (gaiji, reference, title, **id**, indication_size, guide, accent, plist, history, kjump, code,
  **dicapl**, listdis, switch, …).
- `FUN_80271fc4` — attribute dispatcher #2, keyword table @0x8035534c
  (more_srch, narrow_srch, order_srch, center, tts_lang, idec_lang, tts_gaiji, plural, **addin**(idx 8),
  jp_lang, pic_prev, divid_srch, list_idec, …).

So metadata naming/CRLF is **firmware-confirmed correct** — that is not the problem.

## Mechanism 1 — the `addin` handler matches the id against an official whitelist

In `FUN_80271fc4`, case 8 (`addin`):
1. `strncmp(value, "ON", 2)` — i.e. "is the add-in on?". Passes for `ON,hello.d01`.
2. Then it compares the add-in's **id** (RAM @0x8c106076) against a **hardcoded list of official
   Casio add-in product codes** and sets a content-type field (@0x8c1060f8):

   `TS006 TS007 TS008 TS009 TS010 TS011 TS012 TS013 TS015  CF002–CF010  SG005 SG013 SG019
    IW001 IW002  JT015  CI001 CI002 CI003  OB020`

3. If the id matches none — which is the case for `HELLO`, `NDIAG`, `NDUMP` — it falls through to a
   **default handler** `FUN_8027263c(0x194)` and the content-type is left unrecognised.

Homebrew ids never appear in this list, so every one of Brett's add-ins takes the unrecognised path.

## Mechanism 2 — an authorization/presence bitmask

`FUN_8026c604` builds a flags word by probing, on the internal drive:
`authinfo.inf`, `admini.inf`, `user.inf`, `cdauth.inf`, `SOUND\sound.inf` — +0x1000 per file present.
`authinfo.inf` is referenced throughout the add-in subsystem (0x8026xxxx, 0x80303xxx).
If the launch path requires bits that libexword's `dict install` doesn't set up, the add-in bounces.

## Mechanism 3 — the decisive one: there is no generic ".d01 by name" loader

Searching every `.d01` string reference in the OS, the firmware only ever opens/manages **two**
application `.d01` files, both hardcoded:
- `\\drv0\KAISO\_CONTENT\kaiso.d01`
- `\\drv0\SONG\_CONTENT\song.d01`

(the built-in KAISO and SONG apps). **No code opens an add-in's own `.d01`** (e.g. `hello.d01`)
using the filename from the `addin="ON,hello.d01"` attribute. The `addin` handler (case 8) does not
store/use that filename to open a file — it only checks the value starts with `ON` and classifies the
item by its **id** against the official-product whitelist.

Caveat: a path *built at runtime* (e.g. `sprintf("\\drv0\\%s\\_CONTENT\\…", id)`) would not show up as
a static string, so Mechanism 3 is strongly suggestive but not 100% proven by string search alone.

## Working conclusion

This firmware generation (CY104 / CY163 / CY425, OS 2010–2012) recognises an item as a runnable app
only when it maps to known **official content** — by id (TS###/CF###/SG###/IW###/JT###/CI###/OB###,
or the KAISO/SONG app slots). A homebrew add-in with id `HELLO`/`NDIAG`/`NDUMP` is parsed and listed
in 本体保存, but at launch it is unrecognised: it takes a default path with no valid app/content to load,
so it flashes 読み込み中です and returns. The "drop a `.d01` and point `addin=` at it" model that
brain-hackers' exword-template assumes does not appear to be honoured on these units — which fits the
observed universal bounce across all three models and third-party HELLO alike.

## How to reach 100% certainty
1. **Emulation (definitive):** run the launch path in Unicorn SH-4 (ROM already imports as
   SuperH4:BE:32, base 0x80000000), feeding the HELLO add-in's files via stubbed file syscalls, and
   watch which `return 0xffffffff` fires / confirm no add-in `.d01` is opened. Bigger setup.
2. **On-device id test (fast):** repackage one add-in with its `id` set to a whitelisted official code
   (or install it into the KAISO/SONG slot) on the empty XD-D4850 and see if it gets past 読み込み中です.
3. Cross-check against a dictdump image where homebrew is *confirmed* working, and diff the path.

## Next steps
Awaiting Brett's steer on 1 vs 2. Decompiles saved in container `/home/user/decomp`.

Tooling: Ghidra project at container `/home/user/ghidra_proj` (exword), decompiles in `/home/user/decomp`.
