"""Base 65, more values (module/build_b64_more.cpp): tools/tests/host/more_test.cpp built once for a 32-bit target and
run once, every case inside: a pick's starts, a loaded member's parts (by name, held, short, not whole, away and
written back), op1f_more_set and the member handed to the values unit, a wave's move for one block (an effect's in
its block, an engine's at the next render), the heard values, every answer of the three helpers, a broken tail's one
line, the master's effect alone; the unit's own LFO on a more value: the choice of a place (set, got, counted,
dropped), its "lfo" in the member and back through a load, the LFO's moves at the next hand, the LFO page's frame
called first, op1f_lfo_more_get and op1f_lfo_more_set. Built with emscripten and node where both are at hand, else with Visual Studio's
compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also the recipe's side: the unit
listed after base 63's drum voices, the mark and the three helpers exported."""
import json
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "more_test.cpp")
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
        js = os.path.join(out, "more_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, "-I", HOST, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /I "%s" /Fe:more_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HOST, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "more_test.exe")], capture_output=True, text=True, errors="replace")


class MoreValues(unittest.TestCase):
    def test_every_case_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("more host test: ok", done.stdout)

    def test_the_base_offers_it(self):
        with open(os.path.join(ROOT, "packs", "base.json"), encoding="utf-8") as f:
            recipe = json.load(f)
        sources = recipe["sources"]
        self.assertEqual(sources.index("module/build_b64_more.cpp"), sources.index("module/build_b63_drum_voices.s") + 1)
        for name in ("op1f_more_1", "op1f_more_get", "op1f_more_set", "op1f_more_heard"):
            self.assertIn(name, recipe["exports"])
        with open(os.path.join(MODULE, "build_b64_more.cpp"), encoding="utf-8") as f:
            text = f.read()
        self.assertIn('static const char LOG_FILE[] = "../src/main/op1f_more.cpp";', text)
        self.assertIn('#include "build_b64_more.h"', text)


if __name__ == "__main__":
    unittest.main()
