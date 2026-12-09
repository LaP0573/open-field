"""The base's tape view (module/build_r48_tape_view.cpp, base 55) on the PC: tools/tests/host/tape_view_test.cpp built
once for a 32-bit target and run, every case in that one program. Built with emscripten and node where both are at
hand, else with Visual Studio's compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also
the tree's side: the names exported, the source listed, the header's declarations."""
import json
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "tape_view_test.cpp")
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
        js = os.path.join(out, "tape_view_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:tape_view_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "tape_view_test.exe")], capture_output=True, text=True, errors="replace")


class TapeView(unittest.TestCase):
    def test_the_record_and_its_rules_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("tape view host test: ok", done.stdout)

    def test_the_base_offers_it(self):
        with open(os.path.join(ROOT, "packs", "base.json"), encoding="utf-8") as f:
            recipe = json.load(f)
        for name in ("op1f_tape_view", "op1f_tape_view_say", "op1f_tape_view_column", "op1f_tape_view_at", "op1f_tape_view_1",
                     "op1f_tape_view_2"):
            self.assertIn(name, recipe["exports"])
        self.assertIn("module/build_r48_tape_view.cpp", recipe["sources"])
        with open(os.path.join(ROOT, "module", "build_r6e_card.h"), encoding="utf-8") as f:
            header = f.read()
        self.assertIn("const Op1fTapeView* op1f_tape_view(void)", header)
        self.assertIn("int op1f_tape_view_say(const Op1fCard* card, unsigned parts, const Op1fTapeView* view)", header)
        self.assertIn("enum { OP1F_TAPE_VIEW_ROWS = 1, OP1F_TAPE_VIEW_TIME = 2 };", header)
        self.assertIn("enum { OP1F_TAPE_VIEW_RULER = 4 };", header)                       # base 61: a part of its own
        with open(os.path.join(ROOT, "module", "build_r6d_cards.cpp"), encoding="utf-8") as f:
            self.assertIn("if (&op1f_tape_view_tick != 0) op1f_tape_view_tick();", f.read())
        self.assertIn('extern "C" const char op1f_tape_view_1 OP1F_NAMED("op1f_tape_view_1");', header)   # strong: a pack adds the weak
        self.assertIn('extern "C" const char op1f_tape_view_2 OP1F_NAMED("op1f_tape_view_2");', header)   # base 61's second form
        self.assertIn("Op1fTapeTrack ruler;", header)
        self.assertIn("sizeof(Op1fTapeView) == 64", header)
        self.assertIn("int op1f_tape_view_column(unsigned frame, unsigned place, int* column)", header)
        self.assertIn("unsigned op1f_tape_view_at(int column, unsigned place)", header)


if __name__ == "__main__":
    unittest.main()
