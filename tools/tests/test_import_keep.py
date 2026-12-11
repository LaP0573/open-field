"""Base 74: a sound copied onto the unit's disk keeps the members of the base and of packs (module/build_b74_import.h,
open-field issue 186), on the PC. tools/tests/host/import_keep_test.cpp is built once for a 32-bit target and run once,
every case inside, each a named check this test holds: the members the unit's check leaves out put back as they came,
the stock members as the check left them, a refusal and anything not an object left to the check alone with its
answer, the unit's own names left out, the counters' line. Built with emscripten and node where both are at hand, else
with Visual Studio's compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also the tree's
side: both places in both profiles with their stub, the table, the keeps unit's include and frame call, the one walk
from_value and the import share, the harness's names of the unit held to the keeps unit's list, the check described."""
import json
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "import_keep_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")

CHECKS = [
    "synth: op1f_engine, op1f_effect (an object) and a pack's key put back, each equal to what came",
    "synth: the stock members as the check left them",
    "synth: nothing else in the document",
    "synth: the check called once, with the document, kind 0 and the third word as they came",
    "synth: the check's answer 0 passed through",
    "synth: the copy destroyed, nothing left behind",
    "refusal: the document as the check left it, nothing put back",
    "refusal: the check's answer passed through",
    "refusal: a negative answer passed through",
    "refusal: the copy destroyed, nothing left behind",
    "unit's own: a name of the unit's own files the check dropped stays dropped",
    "unit's own: the base's and the pack's members put back beside them",
    "unit's own: nothing left behind",
    "changed: a member the check changed stays changed, a stock name and one of ours alike",
    "changed: the members it left out put back",
    "changed: nothing left behind",
    "not an object: a null document goes to the check alone, its answer passed through",
    "not an object: a null document taken (answer 0): the check alone, nothing made",
    "not an object: a list goes to the check alone",
    "not an object: no document (0) goes to the check alone",
    "not an object: nothing left behind",
    "drum: kind 1 and the third word passed through",
    "drum: op1f_engine, op1f_lfo and op1f_more put back",
    "drum: nothing left behind",
    "left not an object: a check that answers 0 and leaves the document null gets nothing put back",
    "left not an object: the copy destroyed, nothing left behind",
    "empty: a document with no members taken, nothing put back",
    "empty: nothing left behind",
    "walk: every member once, in the order of the names",
    "many: sixty-one members of packs put back with the base's, each with its value",
    "walk: an object with no members: the head first",
    "many: nothing left behind",
    "line: one line at level 3 for the sounds taken since the last, with the members kept",
    "line: none when no sound was taken since",
    "counters: a refusal counts nothing",
    "line: the next sound's own line",
]

PLACES = ("0x8fcc1246", "0x8fcc1734")       # the import's two calls of the check: the synth sound's, the drum kit's
SUM = "0xfbd91a5a"                          # the CRC-32 of the eight bytes at each, in OS 1.7.3+0 (tools/place_sum.py)


def vcvarsall():
    given = os.environ.get("OP1F_VCVARSALL", "")
    if given and os.path.exists(given):
        return given
    if os.name != "nt" or not os.path.exists(VSWHERE):
        return None
    found = subprocess.run([VSWHERE, "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                            "-property", "installationPath"], capture_output=True, text=True)
    path = os.path.join(found.stdout.strip(), "VC", "Auxiliary", "Build", "vcvarsall.bat") if found.stdout.strip() else ""
    return path if path and os.path.exists(path) else None


def build_and_run(out):
    """The harness built and run once: its output, or None when no compiler is at hand."""
    if shutil.which("em++") and shutil.which("node"):
        js = os.path.join(out, "import_keep_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:import_keep_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "import_keep_test.exe")], capture_output=True, text=True, errors="replace")


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


class ImportKeepOnThePc(unittest.TestCase):
    done = None

    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as out:
            cls.done = build_and_run(out)

    def setUp(self):
        if self.done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")

    def test_every_named_check_holds(self):
        text = self.done.stdout + self.done.stderr
        found = {name: status for status, name in re.findall(r"^check (ok|FAIL): (.+?)\r?$", self.done.stdout, re.M)}
        self.assertEqual(sorted(found), sorted(CHECKS), "the harness's checks are the ones this test holds")
        self.assertEqual([name for name in CHECKS if found[name] != "ok"], [], text)
        self.assertEqual(self.done.returncode, 0, text)
        self.assertIn("import keep host test: ok", self.done.stdout)


class ImportKeepInTheTree(unittest.TestCase):
    def test_both_profiles_hold_both_places_calling_ours(self):
        for name in ("op1f-1.7.3.json", "op1f-1.7.3-n2.json"):
            profile = load("profiles", name)
            patches = {p["address"]: p for p in profile["patches"]}
            entries = {e["address"]: e for t in profile["tables"] if t["part"] == "base" for e in t["entries"]}
            for place in PLACES:
                self.assertEqual((patches[place]["length"], patches[place]["sum"], patches[place]["group"]), (8, SUM, "base"), name + " " + place)
                self.assertEqual((entries[place]["form"], entries[place]["target"]), ("call", "op1f_keeps_import_check"), name + " " + place)
                self.assertNotIn("room", entries[place], name + " " + place)
        table = load("module", "build_r6d_base_table.s")
        for place in PLACES:
            self.assertIn(".long 0x00000012, %s, op1f_keeps_import_check, %s, 0" % (place, SUM), table)

    def test_the_keeps_unit_takes_the_header_in_and_says_the_line_from_its_frame(self):
        source = load("module", "build_r6b_keeps.cpp")
        self.assertIn('#include "build_b74_import.h"', source)
        self.assertIn("#define STOCK_SOUND_CHECK ((SoundCheckFn)0x8d4f89ccu)", source)
        frame = source[source.index('extern "C" void op1f_keeps_frame() {'):]
        frame = frame[:frame.index("\n}\n")]
        self.assertEqual(frame.count("import_frame();"), 1)
        # the one walk of an object's members: from_value walks with the header's steps, and no copy of them is left
        walk = source[source.index("static u32 from_value("):]
        walk = walk[:walk.index("\n}\n")]
        for step in ("members_head(value)", "members_first(head)", "members_next(node)", "member_name(node)", "member_value(node)"):
            self.assertIn(step, walk)
        self.assertNotIn("NODE_IS_HEAD", source)
        self.assertNotIn("TREE_HEAD", source)
        header = load("module", "build_b74_import.h")
        self.assertEqual(header.count("STOCK_SOUND_CHECK(json, kind, word)"), 2)     # the three words as they came, alone or around the copy

    def test_the_harness_names_of_the_unit_are_the_keeps_units(self):
        source = load("module", "build_r6b_keeps.cpp")
        listed = source[source.index("static const char NAMES_OF_THE_UNIT[][24] = {"):]
        unit = set(re.findall(r'"([a-z_]+)"', listed[:listed.index("};")]))
        harness = load("tools", "tests", "host", "import_keep_test.cpp")
        used = harness[harness.index("static const char* const UNIT_NAMES[] = {"):]
        used = set(re.findall(r'"([a-z_]+)"', used[:used.index("};")]))
        self.assertTrue(used and used <= unit, sorted(used - unit))

    def test_the_check_is_described(self):
        words = load("profiles", "op1f-1.7.3-interfaces.json")
        self.assertIn("0x8d4f89cc", words["functions"])
        self.assertEqual(words["functions"]["0x8d4f89cc"]["group"], "sounds")


if __name__ == "__main__":
    unittest.main()
