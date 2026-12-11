"""The base's late paint call (module/build_b61_late.cpp, base 61) on the PC: tools/tests/host/late_test.cpp built once
for a 32-bit target and run, every case in that one program. Built with emscripten and node where both are at hand,
else with Visual Studio's compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also the
tree's side: the names exported and no inner one, the source listed, the header's block, the call's place in the cards
unit's frame work, the pages.

  python -I -m unittest discover -s tools/tests -p "test_late.py"
"""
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
HARNESS = os.path.join(HOST, "late_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")
NAMES = ("op1f_late_1", "op1f_late_join")
INNER = ("op1f_late_frame", "op1f_cards_late_call")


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
        js = os.path.join(out, "late_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:late_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "late_test.exe")], capture_output=True, text=True, errors="replace")


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


def between(text, start, end):
    """The text from the line `start` begins to the next `end` (or the end of the text)."""
    at = text.index(start)
    stop = text.find(end, at + len(start))
    return text[at:] if stop < 0 else text[at:stop]


class LatePaint(unittest.TestCase):
    def test_the_join_and_the_walk_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("late paint host test: ok", done.stdout)

    def test_the_base_exports_the_part_and_nothing_inner(self):
        recipe = load("packs", "base.json")
        exports = recipe["exports"]
        self.assertEqual(sorted(e for e in exports if e.startswith("op1f_late")), sorted(NAMES))
        for name in NAMES:
            self.assertEqual(exports.count(name), 1, name)
        for name in INNER:
            self.assertNotIn(name, exports)
        self.assertEqual(recipe["sources"].count("module/build_b61_late.cpp"), 1)

    def test_the_header_block(self):
        text = between(load("module", "build_r6e_card.h"), "// Base 61: the late paint call", "\n// Base ")     # to the next part, or the end
        self.assertEqual(sorted(set(re.findall(r'OP1F_NAMED\("(\w+)"\)', text))), sorted(NAMES))
        self.assertIn('extern "C" const char op1f_late_1 OP1F_NAMED("op1f_late_1");', text)   # strong: a pack adds the weak
        self.assertIn("typedef void (*Op1fLateFn)(const Op1fFrame* frame);", text)
        self.assertIn("enum { OP1F_LATE_JOINS = 16 };", text)
        self.assertIn('extern "C" int op1f_late_join(const Op1fCard* card, Op1fLateFn fn) OP1F_NAMED("op1f_late_join");', text)

    def test_the_call_after_every_frame_function_and_before_the_popups(self):
        """In the cards unit's frame work: the frame functions' loop, then the late walk with the set of the cards it
        called, then each card's measure, then the canvas taken away and the unit's own popups."""
        cards = load("module", "build_r6d_cards.cpp")
        body = between(cards, "extern \"C\" void op1f_cards_frame() {", "\n}\n")
        steps = ["card->frame(&now);", "frame_took[i] += microseconds(stamp() - before);",
                 "if (&op1f_late_frame != 0) op1f_late_frame(&now, &state.framed);", "u32 took = frame_took[i];",
                 "pages.canvas = 0;", "popups_frame(&now, page);"]
        places = [body.find(s) for s in steps]
        self.assertNotIn(-1, places, steps)
        self.assertEqual(places, sorted(places))
        self.assertEqual(body.count("op1f_late_frame("), 1)
        call = between(cards, 'extern "C" void op1f_cards_late_call(unsigned slot, LateFn fn, const Op1fFrame* now) {', "\n}\n")
        for s in ("!op1f_slot_test(&state.framed, slot)", "state.calling_sp = stack_here();", "state.calling = slot + 1u;",
                  "fn(now);", "state.calling = 0;", "frame_took[slot] += microseconds(stamp() - before);"):
            self.assertIn(s, call, s)

    def test_the_pages(self):
        page = between(load("docs", "base.md"), "### Base 61: the late paint call", "\n### ")
        for name in NAMES + ("OP1F_LATE_JOINS", "Op1fLateFn"):
            self.assertIn(name, page, name)
        self.assertIn("[The late paint call](#base-61-the-late-paint-call)", load("docs", "base.md"))
        self.assertIn("`op1f_late_1` (base 61)", load("docs", "packs.md"))


if __name__ == "__main__":
    unittest.main()
