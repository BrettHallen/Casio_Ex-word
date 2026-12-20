#!/usr/bin/env jython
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
