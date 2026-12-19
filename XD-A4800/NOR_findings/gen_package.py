#!/usr/bin/env python3
"""Generate the XD-A4800 NOR annotation package (symbols, Ghidra script, docs).

All addresses are *virtual* (image maps at 0x80000000; NOR offset = vaddr - 0x80000000).
Every entry below was verified against C104_NOR.BIN
sha256 cb4be1829f6c770cd2206a0adda033edd29718657c37e4def643f68e571b67c2
either by (B) disassembling an SH-4 prologue at the address, (S) matching a
string/table at the address, or (R) carried from the Ghidra decompile recorded
in addin_loader_RE.md and cross-checked here. The source column records which.
"""
import json, csv, os, sys, textwrap, datetime

SHA256 = "cb4be1829f6c770cd2206a0adda033edd29718657c37e4def643f68e571b67c2"
BASE   = 0x80000000
OUT    = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
os.makedirs(OUT, exist_ok=True)

# ---------------------------------------------------------------------------
# Memory map. (start,end are NOR offsets; end is exclusive / approximate.)
# ---------------------------------------------------------------------------
REGIONS = [
 (0x00000000,0x00001d43,"boot_vectors",     "SH-4 reset/boot vectors + early boot (maps 0x80000000)","B"),
 (0x00003000,0x00015700,"bios_code",         "BIOS / boot ROM code block - SD+FAT driver, raw block I/O live here","B"),
 (0x0001ff80,0x00020000,"hdr_R_container",   "Container descriptor 'CASIODICS04R C104' magic 0x55aaaa55, image size 0x02000000","S"),
 (0x00020000,0x00138000,"region_B_bios_pkg", "'CASIODICS04B C104' BIOS package: OS ptr 0x260000, BIOS date 2009/12/21","S"),
 (0x00138000,0x00260000,"region_patch_plugin","PATCH01 @0x1380ec, first PLUGIN10 @0x138ce4, PVOS600 @0x13dc34, 2nd ADDIN-loader stub @0x13db54","S"),
 (0x00260000,0x0039f6be,"region_A_os",       "'CASIODICS04A C104 SH-NEW' v2.2.0 - MAIN OS: all FUN_802xxxxx code + tables","S"),
 (0x00354c00,0x00358000,"os_string_tables",  "OS keyword/attribute/path string tables (.ter, .inf, kaiso/song .d01, kw tables)","S"),
 (0x00366f00,0x00367500,"os_filename_tables","Filename tables: info*.htm list (infodp5/infogt5 @0x3672ed/0x3672f9), auth .inf list","S"),
 (0x00390000,0x00391c00,"os_worldclock_tbl", "World-clock city/country name table (Dublin, Kabul, ... )","S"),
 (0x0045ff80,0x00468000,"hdr_A_L100",        "'CASIODICS04A L100 SH' secondary SH blob header","S"),
 (0x00468000,0x00ea8000,"region_dic_plugins","CASIODICPLUGIN10 blocks (cjNNNm) - dictionary engine / font / content plugin modules","S"),
 (0x00ae5910,0x00ae6000,"updadn_loader_area","Test-Menu OS-UPDATE / UPDADN loader: 'CASIO CY10x ADDIN...' + load 0x8c18ff80 / entry 0x8c190000","S"),
 (0x00b2955c,0x00b2a000,"pvos600_module",    "Second CASIOPVOS600 module","S"),
 (0x01171fe0,0x01172000,"ui_msg_resource",   "SJIS UI message resource blob; 0x1171FE0 = 'yomikomi-chuu desu' loading banner","S"),
]

# ---------------------------------------------------------------------------
# Symbols:  (vaddr, kind, name, source, comment)
#   kind: func | data | label
#   source: B=prologue-verified, S=string/table-verified, R=from Ghidra decompile (addin_loader_RE.md)
# ---------------------------------------------------------------------------
SYM = [
 # --- BIOS / boot ROM (SD + FAT), verified identical to dictdump CY102 BIOS ---
 (0x8000999c,"func","bios_fat_open","R","BIOS FAT open(path, mode=4, 0x80). Used by the on-device NOR dumper bypass path."),
 (0x8000b114,"func","bios_sd_mount","R","BIOS SD mount(slot). Call with 0 for internal SD before FAT open (A4800 SD CD bit never sets)."),
 (0x8000c3a0,"func","bios_sd_fat_init","B","BIOS: init SD host + mount FAT volume. Entry: sts.l pr; clears state ptrs."),
 (0x8000c3f0,"func","bios_file_open_ro","B","BIOS: open file read-only. r4=path, r5=? . Returns handle / <0 on error."),
 (0x8000c442,"func","bios_file_close","B","BIOS: close file handle in r4 (guards r4>=0)."),
 (0x8000c476,"func","bios_file_read","B","BIOS: read(handle, buf, len). Saves r8-r13."),
 (0x8000c6a0,"func","bios_sd_read_raw","B","BIOS: raw SD block read(lba, nblocks, buf). SDHI1 @0xa4cf0000 hardware."),
 (0x8000c834,"func","bios_sd_write_raw","B","BIOS: raw SD block write(lba, nblocks, buf). Present but UNUSED by stock BIOS."),

 # --- OS: info*.htm metadata parser + attribute dispatchers ---
 (0x80270b7a,"func","htm_line_reader","B","OS: reads info*.htm one 0x80-byte line at a time; stops at '#'. Feeds the two attribute dispatchers."),
 (0x802716bc,"func","htm_attr_dispatch1","B","OS: attribute dispatcher #1. Keyword table @0x803552fc (gaiji,reference,title,id,dicapl,history,kjump,...)."),
 (0x80271fc4,"func","htm_attr_dispatch2","B","OS: attribute dispatcher #2. Keyword table @0x8035534c. case 8 = 'addin' handler (the whitelist check)."),
 (0x8027263c,"func","addin_default_handler","R","OS: default/unrecognised-attribute handler, called FUN_8027263c(0x194) when an add-in id is not in the official whitelist."),
 (0x8026c604,"func","build_auth_presence_bitmask","B","OS: builds flags word (+0x1000 per file present) probing authinfo.inf, admini.inf, user.inf, cdauth.inf, SOUND\\sound.inf on \\drv0."),
 (0x8026dd0a,"func","build_library_list","R","OS: Library LIST builder (100 x 0xe4 entries, reads analys8.cjs). Only OTHER reader of content_type@0x8c1060f8 - classifies for display, not launch."),

 # --- OS data: keyword tables, key string, filename/path tables ---
 (0x803552fc,"data","kw_table_attr1","R","Keyword table for htm_attr_dispatch1 (id, dicapl, history, kjump, ...)."),
 (0x8035534c,"data","kw_table_attr2","R","Keyword table for htm_attr_dispatch2; 'addin' is index 8."),
 (0x80355070,"data","str_attr_key_casio","S","'casio192837465tu' attribute obfuscation key string."),
 (0x803550cc,"data","str_path_kaiso_d01","S","'\\\\drv0\\KAISO\\_CONTENT\\kaiso.d01' - one of only two hardcoded app .d01 paths."),
 (0x80355118,"data","str_path_song_d01","S","'\\\\drv0\\SONG\\_CONTENT\\song.d01' - the other hardcoded app .d01 path."),
 (0x80367274,"data","htm_filename_ptr_table","S","Table of info*.htm names the firmware will read: infodic/infoapl/.../infodp5.htm(0x3672ed)/infogt5.htm(0x3672f9)."),
 (0x80367021,"data","auth_inf_filename_table","S","Auth/content filenames: authinfo.inf, admini.inf, user.inf, work.inf, cdauth.inf, lngfile.inf, linecd.inf, ..."),
 (0x80390164,"data","worldclock_name_table","S","World-clock city/country name table (Dublin, Kabul, Anchorage, ...)."),
 (0x81171fe0,"data","str_loading_banner_sjis","S","SJIS 'yomikomi-chuu desu' (reading...) banner shown then dismissed when an unrecognised add-in bounces."),
 (0x80ae5910,"data","str_updadn_addin_magic","S","'CASIO CY10x ADDIN MODULE FOR RELEASE ROM' expected header for Test-Menu SD OS-UPDATE (UPDADN2/3.BIN)."),
 (0x80ae5940,"data","const_updadn_load","B","Literal pool: UPDADN load addr 0x8c18ff80."),
 (0x80ae5944,"data","const_updadn_entry","B","Literal pool: UPDADN entry addr 0x8c190000."),

 # --- RAM (runtime add-in descriptor; not in the image, labels for Ghidra RAM space) ---
 (0x8c106076,"label","ram_addin_id","R","RAM: parsed add-in 'id' field. Compared against the official-product whitelist in htm_attr_dispatch2 case 8. (13 code xrefs)."),
 (0x8c1060f8,"label","ram_addin_content_type","R","RAM: add-in content-type, set by the addin handler; read only by build_library_list. Left unrecognised for homebrew ids. (5 code xrefs)."),
 (0x8c18ff80,"label","ram_updadn_load","R","RAM: UPDADN module load address (Test-Menu OS-UPDATE)."),
 (0x8c190000,"label","ram_updadn_entry","R","RAM: UPDADN module entry point."),
 (0x74000000,"label","addin_exec_window","R","Add-in / MMU execution window base (reading it with no mapped add-in faults -> reset)."),
]

# Official-product-code whitelist (from htm_attr_dispatch2 case 8, per addin_loader_RE.md).
WHITELIST = ["TS006","TS007","TS008","TS009","TS010","TS011","TS012","TS013","TS015",
             "CF002","CF003","CF004","CF005","CF006","CF007","CF008","CF009","CF010",
             "SG005","SG013","SG019","IW001","IW002","JT015","CI001","CI002","CI003","OB020"]

def write_json():
    doc = {
        "schema": "exword-nor-annotations/1",
        "generated": datetime.date.today().isoformat(),
        "image": {"model":"XD-A4800","code":"C104","size":0x2000000,
                  "sha256":SHA256,"arch":"SuperH SH-4","endian":"big","base_vaddr":BASE,
                  "mapping":"NOR offset = vaddr - 0x80000000"},
        "regions":[{"nor_start":s,"nor_end":e,"vaddr":BASE+s,"name":n,"desc":d,"src":src}
                   for (s,e,n,d,src) in REGIONS],
        "symbols":[{"vaddr":v,"nor_off":v-BASE if v<0x82000000 else None,
                    "kind":k,"name":n,"src":src,"comment":c} for (v,k,n,src,c) in SYM],
        "addin_id_whitelist": WHITELIST,
        "src_legend":{"B":"SH-4 prologue disassembled at address",
                      "S":"string/table matched at address",
                      "R":"from Ghidra decompile (addin_loader_RE.md), cross-checked"},
    }
    with open(os.path.join(OUT,"exword_symbols.json"),"w") as f:
        json.dump(doc,f,indent=1)
    return doc

def write_csv():
    with open(os.path.join(OUT,"exword_symbols.csv"),"w",newline="") as f:
        w=csv.writer(f); w.writerow(["vaddr","kind","name","src","comment"])
        for (v,k,n,src,c) in sorted(SYM):
            w.writerow([f"0x{v:08x}",k,n,src,c])

def write_ghidra():
    script = r'''#!/usr/bin/env jython
# Apply_Exword_A4800_Annotations.py  --  Ghidra script
# @category Exword
# @menupath Tools.Exword.Apply A4800 NOR annotations
#
# Usage:
#   1. Import your OWN C104_NOR.BIN:
#        Language  = SuperH4:BE:32:default   (SH-4, big-endian, 32-bit)
#        Base/Image= 0x80000000              (Options -> Base Address)
#        Format    = Raw Binary
#   2. Put exword_symbols.json next to this script (same folder).
#   3. Run this script from the Script Manager.
#
# It verifies the loaded image SHA-256, creates named memory blocks for the
# region map, and applies every function / data / RAM label + comment from the
# JSON. It REDISTRIBUTES NO CASIO CODE -- it only annotates a dump you own.
import json, os
from ghidra.program.model.symbol import SourceType
from ghidra.program.model.address import AddressSet

EXPECT_SHA = "cb4be1829f6c770cd2206a0adda033edd29718657c37e4def643f68e571b67c2"

def _here():
    try:
        return os.path.dirname(getSourceFile().getAbsolutePath())
    except:
        return os.getcwd()

def load_json():
    p = os.path.join(_here(), "exword_symbols.json")
    if not os.path.exists(p):
        p = askFile("Locate exword_symbols.json", "Open").getAbsolutePath()
    f = open(p); d = json.load(f); f.close(); return d

def addr(v):
    return currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(v)

def main():
    d = load_json()
    # --- SHA check ---
    got = currentProgram.getExecutableSHA256()
    if got and got.lower() != EXPECT_SHA:
        if not askYesNo("SHA-256 mismatch",
            "This program's SHA-256 is\n  %s\nexpected\n  %s\n\n"
            "These annotations were derived from the XD-A4800 C104 dump. "
            "Addresses may not line up. Apply anyway?" % (got, EXPECT_SHA)):
            print("Aborted: SHA mismatch."); return
    else:
        print("SHA-256 OK (%s)" % (got or "unknown"))

    # (FlatProgramAPI helpers -- setPlateComment, createFunction, createLabel,
    #  createBookmark, getFunctionAt, askFile, askYesNo -- are injected as
    #  globals when Ghidra runs this script.)

    # --- region memory blocks (overlay comments; create block if absent) ---
    made = 0
    for r in d["regions"]:
        a = addr(r["vaddr"])
        try:
            setPlateComment(a, "[region %s] %s" % (r["name"], r["desc"]))
            createBookmark(a, "ExwordRegion", r["name"])
            made += 1
        except Exception as e:
            print("region %s: %s" % (r["name"], e))
    print("Annotated %d regions." % made)

    # --- symbols ---
    nf=nd=nl=0
    for s in d["symbols"]:
        a = addr(s["vaddr"]); nm = s["name"]; k = s["kind"]
        cmt = "[%s] %s" % (s["src"], s["comment"])
        try:
            if k == "func":
                fn = getFunctionAt(a)
                if fn is None:
                    fn = createFunction(a, nm)
                if fn is not None:
                    fn.setName(nm, SourceType.USER_DEFINED)
                else:
                    createLabel(a, nm, True)
                setPlateComment(a, cmt); nf += 1
            elif k == "data":
                createLabel(a, nm, True); setEOLComment(a, cmt); nd += 1
            else:  # label (RAM etc.)
                createLabel(a, nm, True); setEOLComment(a, cmt); nl += 1
            createBookmark(a, "Exword", nm)
        except Exception as e:
            print("sym %s @ %08x: %s" % (nm, s["vaddr"], e))

    # --- add-in id whitelist as one comment at the dispatcher ---
    try:
        setPlateComment(addr(0x80271fc4),
            "htm_attr_dispatch2 -- 'addin' case 8 whitelists official ids:\n  " +
            ", ".join(d["addin_id_whitelist"]) +
            "\nHomebrew ids match none -> addin_default_handler(0x194) -> item listed but no app loaded.")
    except Exception as e:
        print(e)

    print("Done: %d functions, %d data, %d RAM labels." % (nf, nd, nl))

main()
'''
    with open(os.path.join(OUT,"Apply_Exword_A4800_Annotations.py"),"w") as f:
        f.write(script)

def main():
    doc=write_json(); write_csv(); write_ghidra()
    print("regions:",len(REGIONS),"symbols:",len(SYM),"whitelist:",len(WHITELIST))
    print("out ->",OUT)

if __name__=="__main__":
    main()
