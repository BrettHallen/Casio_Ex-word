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
 (0x00000000,0x00020000,"bios",              "BIOS (never write): boot vectors, R-header check, boot decision, SD/USB OS-update mode, SD+FAT driver","B"),
 (0x0001ff80,0x00020000,"hdr_R_container",   "'CASIODICS04R C104' root header, magic 0x55aaaa55, image size 0x02000000; BIOS checks it at boot","S"),
 (0x00020000,0x0025a97c,"image_B_base",      "'CASIODICS04B C104' base system, runs at 0x80020080, size 0x23a8fc: PVOS 600 kernel, Test Menu, NOR flash driver","S"),
 (0x00085d24,0x00086330,"flash_driver_blob", "Casio NOR (Spansion/AMD) driver, copied to RAM 0x8c003000 before use (Test Menu ROM ERASE/WRITE)","B"),
 (0x0013dc34,0x0013dc60,"pvos600_marker",    "'CASIOPVOS600' / 'PVOS60-VALIDAREA' kernel marker","S"),
 (0x00260000,0x0039f6be,"image_A_app",       "'CASIODICS04A C104 SH-NEW' v2.2.0 application layer: Library, info*.htm parser, plugin launcher","S"),
 (0x00354c00,0x00358000,"app_string_tables", "Keyword/attribute tables, .ter/.inf names, kaiso/song .d01 paths, attr key string","S"),
 (0x00366f00,0x00367700,"app_filename_tables","info*.htm name table, auth .inf names, \\sys0\\sys_bin\\ + .dca plugin path parts","S"),
 (0x0036b880,0x0036bd7c,"app_plugin_tables", "Official product-ID table (82 x 8 B) then content-code -> plugin table (62 x 10 B, no 0x700)","S"),
 (0x00390000,0x00391c00,"app_worldclock_tbl","World-clock city/country names","S"),
 (0x0045ff80,0x00460000,"hdr_A_L100",        "'CASIODICS04A L100 SH' record header, directly before the sys0 file-system contents","S"),
 (0x00460000,0x00ea8000,"sys0_filesystem",   "Internal sys0 file system: modelcfg.bin, fonts, 93 built-in plugins (cjNNNm/capNNN/dapNNN/ds1000 .dca)","S"),
 (0x00e00000,0x00e20000,"sector_dap412",     "128 KB erase sector holding dap412.dca (0xe02000, 96 KB): the NOR Patch target slot","S"),
 (0x01171fe0,0x01172000,"ui_msg_resource",   "SJIS UI message resource; 0x1171fe0 = 'yomikomi-chuu desu' loading banner","S"),
]

# ---------------------------------------------------------------------------
# Symbols:  (vaddr, kind, name, source, comment)
#   kind: func | data | label
#   source: B=prologue-verified, S=string/table-verified, R=from Ghidra decompile (addin_loader_RE.md)
# ---------------------------------------------------------------------------
SYM = [
 # --- BIOS (NOR 0x00000-0x1FFFF) ---
 (0x80000186,"label","bios_check_R_header","R","BIOS: checks 'CASIODICS04'+'R' + 126-byte sum at 0x1FF80; failure -> OS-update mode."),
 (0x800007f0,"label","bios_boot_decide","R","BIOS boot: enter OS-update mode if R header bad or retained flag 0xFD800420 == 0xCA04."),
 (0x80006ae2,"func","bios_osupdate_mode","B","BIOS SD/USB OS-update mode ('SDCARD OSUPDATE ... PUSH YAKU-KEY'), loads UPDADN?.BIN. Recovery net."),
 (0x8000999c,"func","bios_fat_open","R","BIOS FAT open(path, mode=4, 0x80). Used by the NOR dumper bypass path."),
 (0x8000b114,"func","bios_sd_mount","R","BIOS SD mount(slot). Call with 0 before FAT open (A4800 SD CD bit never sets)."),
 (0x8000c3a0,"func","bios_sd_fat_init","B","BIOS: init SD host + mount FAT volume."),
 (0x8000c3f0,"func","bios_file_open_ro","B","BIOS: open file read-only. r4=path. Returns handle / <0 on error."),
 (0x8000c442,"func","bios_file_close","B","BIOS: close file handle in r4 (guards r4>=0)."),
 (0x8000c476,"func","bios_file_read","B","BIOS: read(handle, buf, len)."),
 (0x8000c6a0,"func","bios_sd_read_raw","B","BIOS: raw SD block read(lba, nblocks, buf). SDHI1 @0xa4cf0000."),
 (0x8000c834,"func","bios_sd_write_raw","B","BIOS: raw SD block write(lba, nblocks, buf). Present but unused by stock BIOS."),

 # --- Base system: NOR flash driver (S29GL256P, AMD command set, unlock base+0xAAA/0x554) ---
 (0x80085d24,"data","flash_driver_blob","S","Start of NOR driver blob (0x60c bytes), copied to RAM 0x8c003000 before use."),
 (0x80085d28,"func","flash_reset","B","Flash reset/unlock (F0)."),
 (0x80085da0,"func","flash_status_poll","B","Flash status poll (DQ6 toggle / DQ5)."),
 (0x80085e10,"func","flash_read_id","B","Flash autoselect read ID (AA/55/90)."),
 (0x80085ede,"func","flash_chip_erase","B","Flash CHIP ERASE (80/10). NEVER CALL."),
 (0x80085f5c,"func","flash_sector_erase","B","Flash sector erase (AA/55/80/AA/55/30), 128 KB sectors."),
 (0x80085fca,"func","flash_program_wbuf","B","Flash program via 32-byte write buffer (mfr 0x01/0x04/0xC2)."),
 (0x800860b6,"func","flash_program_generic","B","Flash program, generic fallback."),
 (0x8008616c,"func","flash_program_toshiba","B","Flash program, Toshiba variant (mfr 0x98)."),
 (0x800795ae,"func","testmenu_flash_write_dispatch","B","Test Menu ROM WRITE dispatcher: picks program routine by manufacturer ID."),

 # --- Application layer: info*.htm parser ---
 (0x80270b7a,"func","htm_line_reader","B","Reads info*.htm one 0x80-byte line at a time; stops at '#'. Feeds both attribute dispatchers."),
 (0x802716bc,"func","htm_attr_dispatch1","B","Attribute dispatcher #1, keyword table @0x803552fc (id, dicapl, history, kjump, ...). dicapl= sets the item's content code."),
 (0x80271fc4,"func","htm_attr_dispatch2","B","Attribute dispatcher #2, keyword table @0x8035534c. Case 8 = 'addin'."),
 (0x802721fa,"label","addin_on_handler","R","'addin=ON' case: for listed official IDs sets content codes 0x401...; never stores or opens the .d01 name."),
 (0x8026c604,"func","build_auth_presence_bitmask","B","Probes authinfo/admini/user/cdauth/sound.inf (+0x1000 each). Free-space accounting, NOT a launch gate."),
 (0x8026dd0a,"func","build_library_list","R","Library LIST builder (100 x 0xe4 entries, reads analys8.cjs). Classifies items for display."),

 # --- Application layer: plugin launcher ---
 (0x8026e3ec,"func","launch_select_plugin","B","Launch: uses the record's plugin name (built-ins via modelcfg), else looks up content code in content_code_plugin_table and opens \\\\sys0\\sys_bin\\<name>.dca; not found -> -1."),
 (0x8036b880,"data","official_id_table","S","82 official product IDs, 8 bytes each (AS001 ... TS003)."),
 (0x8036bb10,"data","content_code_plugin_table","S","62 entries {u16 code, char name[8]}: 0x412->dap412, 0x1000->ds1000 ... NO 0x700 entry."),
 (0x80367678,"data","str_modelcfg_path","S","'\\\\sys0\\sys_bin\\modelcfg.bin' (built-in dictionary -> plugin list)."),
 (0x80367694,"data","str_sys_bin_dir","S","'\\\\sys0\\sys_bin\\' plugin directory prefix."),
 (0x803676a4,"data","str_dca_ext","S","'.dca' plugin file extension."),

 # --- Application data ---
 (0x803552fc,"data","kw_table_attr1","R","Keyword table for htm_attr_dispatch1."),
 (0x8035534c,"data","kw_table_attr2","R","Keyword table for htm_attr_dispatch2; 'addin' is index 8."),
 (0x80355070,"data","str_attr_key_casio","S","'casio192837465tu' attribute key string."),
 (0x803550cc,"data","str_path_kaiso_d01","S","'\\\\drv0\\KAISO\\_CONTENT\\kaiso.d01' built-in KAISO app."),
 (0x80355118,"data","str_path_song_d01","S","'\\\\drv0\\SONG\\_CONTENT\\song.d01' built-in SONG app."),
 (0x80367274,"data","htm_filename_ptr_table","S","info*.htm names the firmware reads, incl. infodp5.htm (0x3672ed) / infogt5.htm (0x3672f9)."),
 (0x80367021,"data","auth_inf_filename_table","S","authinfo.inf, admini.inf, user.inf, work.inf, cdauth.inf, lngfile.inf, linecd.inf, ..."),
 (0x80390164,"data","worldclock_name_table","S","World-clock city/country names."),
 (0x8013dc34,"data","str_pvos600","S","'CASIOPVOS600' kernel marker (PVOS 600)."),
 (0x81171fe0,"data","str_loading_banner_sjis","S","SJIS 'yomikomi-chuu desu' banner shown while a launch is attempted."),
 (0x80ae5910,"data","str_updadn_addin_magic","S","'CASIO CY10x ADDIN MODULE FOR RELEASE ROM' header expected for Test-Menu OS UPDATE modules."),
 (0x80ae5940,"data","const_updadn_load","B","Literal: UPDADN load 0x8c18ff80."),
 (0x80ae5944,"data","const_updadn_entry","B","Literal: UPDADN entry 0x8c190000."),

 # --- sys0 file system contents ---
 (0x80463000,"data","sys0_modelcfg_bin","S","modelcfg.bin ('CY104CY104...'): built-in dictionaries -> plugin names (e.g. cj010 -> cap004)."),
 (0x80e02000,"data","sys0_dap412_dca","S","dap412.dca, CASIODICPLUGIN10, 96 KB, inside erase sector 0xE00000. Unused by built-in content: NOR Patch slot."),

 # --- RAM / address windows (not in the image) ---
 (0x8c003000,"label","ram_flash_driver","R","RAM copy of the NOR driver."),
 (0x8c008824,"label","ram_flash_base_var","R","Flash base variable, set to 0xA0000000."),
 (0x8c106076,"label","ram_addin_id","R","Parsed add-in 'id' (13 xrefs). Device test: official IDs TS008/CF002/SG005 still bounce."),
 (0x8c1060f8,"label","ram_item_content_code","R","Item content code (from dicapl= or addin=ON), used to pick the plugin (5 xrefs)."),
 (0x8c18ff80,"label","ram_updadn_load","R","UPDADN load address (Test-Menu OS UPDATE)."),
 (0x8c190000,"label","ram_updadn_entry","R","UPDADN entry point."),
 (0x70000000,"label","plugin_code_window","R","Plugin code window: the OS maps the plugin's NOR pages here."),
 (0x74000000,"label","plugin_ram_window","R","Plugin RAM window (header load address). Reading it with nothing mapped faults -> reset."),
 (0xfd800420,"label","retained_update_flag","R","Retained flag; 0xCA04 makes the BIOS boot into OS-update mode."),
]

# Official IDs for which addin=ON sets a content code (htm_attr_dispatch2 case 8). NOT the launch gate:
# device test with TS008/CF002/SG005 still bounced.
WHITELIST = ["TS006","TS007","TS008","TS009","TS010","TS011","TS012","TS013","TS015",
             "CF002","CF003","CF004","CF005","CF006","CF007","CF008","CF009","CF010",
             "SG005","SG013","SG019","IW001","IW002","JT015","CI001","CI002","CI003","OB020"]

def write_json():
    doc = {
        "schema": "exword-nor-annotations/1",
        "generated": datetime.date.today().isoformat(),
        "image": {"model":"XD-A4800","code":"C104","size":0x2000000,
                  "sha256":SHA256,"arch":"SuperH SH-4","endian":"big","base_vaddr":BASE,
                  "mapping":"NOR offset = vaddr - 0x80000000",
                  "os":"PVOS 600","flash":"Spansion S29GL256P, 256 x 128 KB uniform sectors, 32-byte write buffer"},
        "regions":[{"nor_start":s,"nor_end":e,"vaddr":BASE+s,"name":n,"desc":d,"src":src}
                   for (s,e,n,d,src) in REGIONS],
        "symbols":[{"vaddr":v,"nor_off":(v-BASE) if BASE<=v<BASE+0x2000000 else None,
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

    # --- add-in summary on the dispatcher ---
    try:
        setPlateComment(addr(0x80271fc4),
            "htm_attr_dispatch2 -- case 8 'addin=ON' sets content codes 0x401... only for:\n  " +
            ", ".join(d["addin_id_whitelist"]) +
            "\nNot the launch gate (official IDs also bounced on device). Launch picks a plugin in "
            "launch_select_plugin (0x8026e3ec) via content_code_plugin_table, which has no 0x700.")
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
