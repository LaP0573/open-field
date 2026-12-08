"""Base 65, the LFO page's side of the unit's LFO on more values (module/build_b65_lfo_walk.cpp):
tools/tests/host/lfo_walk_test.cpp built once for a 32-bit target and run once, every case inside: the red knob's walk
(its start at the parameter's end with more values, its steps at 4369 and 8738 turn units, its stop at the last, the
way back and the drop), the red tap's order on the value and random kinds over eight and four parameters and its hand
on at the last more value, the name, the frame's drop at the second frame in a row, nothing taken on another screen,
under shift or on knobs 0 to 2. Built with emscripten and node where both are at hand, else with Visual Studio's
compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also the callers' side: the cards
unit asks the knob and the tap after the packs and before the hosted page, weakly; the effects unit asks the name first."""
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "lfo_walk_test.cpp")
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
        js = os.path.join(out, "lfo_walk_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, "-I", HOST, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /I "%s" /Fe:lfo_walk_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HOST, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "lfo_walk_test.exe")], capture_output=True, text=True, errors="replace")


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def body(text, signature):
    """The text of the function that begins with `signature`, to its closing brace at the line's start."""
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


class LfoWalk(unittest.TestCase):
    def test_every_case_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("lfo walk host test: ok", done.stdout)

    def test_the_cards_unit_asks_after_the_packs(self):
        cards = read("module", "build_r6d_cards.cpp")
        for name in ("op1f_lfo_more_turn", "op1f_lfo_more_down", "op1f_lfo_more_up"):
            self.assertRegex(cards, r'extern "C" int %s\([^)]*\) OP1F_NAMED\("%s"\) __attribute__\(\(weak\)\);' % (name, name))
        for signature, name in (('extern "C" int op1f_input_turn(int knob, int turn) {', "op1f_lfo_more_turn"),
                                ('extern "C" int op1f_input_down(const u32* record, int shifted) {', "op1f_lfo_more_down"),
                                ('extern "C" int op1f_input_up(int key) {', "op1f_lfo_more_up")):
            text = body(cards, signature)
            calls = [m.start() for m in re.finditer(r"&%s != 0 && %s\(" % (name, name), text)]
            self.assertEqual(len(calls), 2, signature)                            # where no pack takes input, and where none took it
            self.assertGreater(calls[0], text.index("top_input("))
            if "hosted_takes(" in text:
                self.assertLess(calls[1], text.index("hosted_takes("))

    def test_the_effects_unit_asks_the_name_first(self):
        effects = read("module", "build_r6d_effects.cpp")
        text = body(effects, 'extern "C" const char* op1f_fx_names_do(unsigned kind, int index) {')
        self.assertLess(text.index("LFO_MORE_NAME(kind, index)"), text.index("NAMES_KIND_ENGINE"))
        self.assertIn('extern "C" const char* op1f_lfo_more_name(unsigned kind, int index) OP1F_NAMED("op1f_lfo_more_name") __attribute__((weak));', effects)


if __name__ == "__main__":
    unittest.main()
