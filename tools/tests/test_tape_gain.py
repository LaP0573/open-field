"""The base's tape gain (module/build_b56_tape_gain.cpp, base 56) on the PC: tools/tests/host/tape_gain_test.cpp built
once for a 32-bit target and run, every case in that one program. Built with emscripten and node where both are at
hand, else with Visual Studio's compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also
the tree's side: the names exported, the source listed, the header's declarations, the place in both profiles."""
import json
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "tape_gain_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")
PLACE = "0x11a08242"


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
        js = os.path.join(out, "tape_gain_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:tape_gain_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "tape_gain_test.exe")], capture_output=True, text=True, errors="replace")


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


class TapeGain(unittest.TestCase):
    def test_the_join_and_the_block_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("tape gain host test: ok", done.stdout)

    def test_the_base_offers_it(self):
        recipe = load("packs", "base.json")
        for name in ("op1f_tape_gain_join", "op1f_tape_gain", "op1f_tape_gain_1"):
            self.assertIn(name, recipe["exports"])
        self.assertIn("module/build_b56_tape_gain.cpp", recipe["sources"])
        self.assertNotIn("op1f_track_gain_join", recipe["exports"])      # 8 tracks' own name: never offered by the base
        header = load("module", "build_r6e_card.h")
        self.assertIn('extern "C" const char op1f_tape_gain_1 OP1F_NAMED("op1f_tape_gain_1");', header)   # strong: a pack adds the weak
        self.assertIn("typedef void (*Op1fTapeGainFn)(int* gains);", header)
        self.assertIn("int op1f_tape_gain_join(const Op1fCard* card, Op1fTapeGainFn fn)", header)
        self.assertIn("const volatile int* op1f_tape_gain(void)", header)
        self.assertIn("enum { OP1F_TAPE_GAIN_TRACKS = 8, OP1F_TAPE_GAIN_JOINS = 8 };", header)

    def test_the_place_in_both_profiles_and_the_table(self):
        for profile in ("op1f-1.7.3.json", "op1f-1.7.3-n2.json"):
            d = load("profiles", profile)
            patches = [p for p in d["patches"] if p["address"] == PLACE]
            self.assertEqual(len(patches), 1, profile)
            self.assertEqual((patches[0]["length"], patches[0]["group"]), (8, "base"), profile)
            entries = [e for t in d["tables"] if t["part"] == "base" for e in t["entries"] if e["address"] == PLACE]
            self.assertEqual(len(entries), 1, profile)
            self.assertEqual((entries[0]["form"], entries[0]["target"]), ("call", "op1f_tape_gain_place"), profile)
        table = load("module", "build_r6d_base_table.s")
        self.assertEqual(table.count(", 0x11a08242, op1f_tape_gain_place, "), 1)
        self.assertIn("    .long 0x00000011, 0x11a08242, op1f_tape_gain_place, ", table)   # a call in L1 code, no trampoline


if __name__ == "__main__":
    unittest.main()
