"""The base's tape place and capture (module/build_b71_tape_capture.cpp, base 71) on the PC: tools/tests/host/
tape_capture_test.cpp, with the tape gain it rides (module/build_b56_tape_gain.cpp), built once for a 32-bit target and
run, every case in that one program. Built with emscripten and node where both are at hand, else with Visual Studio's
compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also the tree's side: the names
exported, the source listed, the header's declarations, the stages unit's calls."""
import json
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "tape_capture_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")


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
        js = os.path.join(out, "tape_capture_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:tape_capture_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "tape_capture_test.exe")], capture_output=True, text=True, errors="replace")


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


NAMES = ("op1f_tape_now", "op1f_tape_capture", "op1f_tape_capture_state", "op1f_tape_capture_end", "op1f_tape_capture_1")


class TapeCapture(unittest.TestCase):
    def test_the_capture_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("tape capture host test: ok", done.stdout)

    def test_the_base_offers_it(self):
        recipe = load("packs", "base.json")
        for name in NAMES:
            self.assertIn(name, recipe["exports"])
        for inner in ("op1f_tape_capture_block", "op1f_tape_capture_place", "op1f_tape_capture_frame", "op1f_stages_want"):
            self.assertNotIn(inner, recipe["exports"])                      # the base's own calls between its units
        self.assertIn("module/build_b71_tape_capture.cpp", recipe["sources"])
        header = load("module", "build_r6e_card.h")
        self.assertIn('extern "C" const char op1f_tape_capture_1 OP1F_NAMED("op1f_tape_capture_1");', header)   # strong: a pack adds the weak
        self.assertIn("int op1f_tape_now(Op1fTapeNow* now)", header)
        self.assertIn("int op1f_tape_capture(const Op1fCard* card, const Op1fTapeCapture* capture)", header)
        self.assertIn("int op1f_tape_capture_state(const Op1fCard* card, unsigned* frames)", header)
        self.assertIn("void op1f_tape_capture_end(const Op1fCard* card)", header)
        self.assertIn("OP1F_TAPE_CAPTURE_SETTLE = 4096", header)
        self.assertIn("OP1F_TAPE_CAPTURE_QUIET = 1,", header)
        self.assertIn("OP1F_TAPE_CAPTURE_BETWEEN = 2 }", header)
        self.assertIn("OP1F_TAPE_FRAMES = 15876000", header)

    def test_the_places_it_rides(self):
        gain = load("module", "build_b56_tape_gain.cpp")
        self.assertIn("int heard = op1f_tape_capture_block();", gain)
        stages = load("module", "build_r5_stages.cpp")
        self.assertIn("op1f_tape_capture_place(place, left, right);", stages)                       # after every stage
        self.assertIn("op1f_tape_capture_place(place, BUFFER(INSTRUMENT_LEFT), BUFFER(INSTRUMENT_RIGHT));", stages)   # an extra's render
        self.assertIn("op1f_tape_capture_frame();", stages)
        self.assertIn("op1f_stages_at[p] = enrolled_words[p] + ((wanted >> p) & 1u);", stages)
        unit = load("module", "build_b71_tape_capture.cpp")
        self.assertIn("static const i32 CAPTURE_SAMPLE_OFFSET = 0;", unit)


if __name__ == "__main__":
    unittest.main()
