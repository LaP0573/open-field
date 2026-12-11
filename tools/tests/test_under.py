"""The base's paint under the unit's notices (module/build_b73_under.cpp, base 73) on the PC: tools/tests/host/under_test.cpp
built once for a 32-bit target and run, every case in that one program. Built with emscripten and node where both are at
hand, else with Visual Studio's compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also
the tree's side: the names exported and no inner one, the source listed, the header's block, the call's place in the
cards unit's frame work and the ask for the next loop after it, the stub's read of that ask, the loop's stock hold,
the pages.

  python -I -m unittest discover -s tools/tests -p "test_under.py"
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
HARNESS = os.path.join(HOST, "under_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")
NAMES = ("op1f_under_1", "op1f_under_join")
INNER = ("op1f_under_frame", "op1f_under_wanted", "op1f_under_hold", "op1f_cards_late_call")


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
        js = os.path.join(out, "under_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:under_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "under_test.exe")], capture_output=True, text=True, errors="replace")


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


def between(text, start, end):
    """The text from the line `start` begins to the next `end` (or the end of the text)."""
    at = text.index(start)
    stop = text.find(end, at + len(start))
    return text[at:] if stop < 0 else text[at:stop]


def in_order(test, text, steps):
    """Each of `steps` in `text`, each after the one before."""
    at = 0
    for s in steps:
        found = text.find(s, at)
        test.assertNotEqual(found, -1, "%r not found after %r" % (s, text[max(0, at - 80):at]))
        at = found + len(s)


class UnderPaint(unittest.TestCase):
    def test_the_join_the_walk_and_the_ask_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("under paint host test: ok", done.stdout)

    def test_the_base_exports_the_part_and_nothing_inner(self):
        recipe = load("packs", "base.json")
        exports = recipe["exports"]
        self.assertEqual(sorted(e for e in exports if e.startswith("op1f_under")), sorted(NAMES))
        for name in NAMES:
            self.assertEqual(exports.count(name), 1, name)
        for name in INNER:
            self.assertNotIn(name, exports)
        self.assertEqual(recipe["sources"].count("module/build_b73_under.cpp"), 1)
        self.assertEqual(recipe["sources"].count("module/build_r6d_popups.s"), 1)
        unit = load("module", "build_b73_under.cpp")
        self.assertIn('static const char LOG_FILE[] = "../src/main/op1f_under.cpp";', unit)
        self.assertIn("const char op1f_under_1 = 1;", unit)

    def test_the_header_block(self):
        text = between(load("module", "build_r6e_card.h"), "// Base 73: paint under the unit's notices", "\n// Base ")   # to the next part, or the end
        self.assertEqual(sorted(set(re.findall(r'OP1F_NAMED\("(\w+)"\)', text))), sorted(NAMES))
        self.assertIn('extern "C" const char op1f_under_1 OP1F_NAMED("op1f_under_1");', text)   # strong: a pack adds the weak
        self.assertIn("typedef void (*Op1fUnderFn)(const Op1fFrame* frame);", text)
        self.assertIn("enum { OP1F_UNDER_JOINS = 16 };", text)
        self.assertIn('extern "C" int op1f_under_join(const Op1fCard* card, Op1fUnderFn fn) OP1F_NAMED("op1f_under_join");', text)

    def test_the_call_before_every_frame_function_and_the_ask_after_the_frame(self):
        """In the cards unit's frame work: each card's time from 0, the under walk with the set of the cards called,
        the popups held back for it, the frame functions' loop adding to the time, the late walk, each card's measure,
        the canvas taken away, the unit's own popups over a page, the page's hold, then the next loop's ask."""
        cards = load("module", "build_r6d_cards.cpp")
        body = between(cards, "extern \"C\" void op1f_cards_frame() {", "\n}\n")
        early = between(body, "if (!op1f_slot_any(&state.framed)", "return;")
        in_order(self, early, ["held_frame(0, 0);", "hold_frame(0, 0, 0);", "op1f_under_hold = 0;"])
        steps = ["away_paint(now.screen);", "frame_took[i] = 0;",
                 "if (&op1f_under_frame != 0) op1f_under_frame(&now, &state.framed);", "under_frame_draw();",
                 "card->frame(&now);", "frame_took[i] += microseconds(stamp() - before);",
                 "if (&op1f_late_frame != 0) op1f_late_frame(&now, &state.framed);", "u32 took = frame_took[i];",
                 "pages.canvas = 0;", "popups_frame(&now, page);", "hold_frame(page, handed.held, over);",
                 "op1f_under_hold = &op1f_under_wanted != 0 && op1f_under_wanted(&state.framed) ? 1u : 0u;",
                 "if (op1f_under_hold != 0 && held.screens == 0) held.screens = STOCK_SCREENS();",   # the loop's table, where no page read it
                 "if (!period && !why) return;"]
        in_order(self, body, steps)
        self.assertEqual(body.count("op1f_under_frame("), 1)
        self.assertEqual(body.count("op1f_under_wanted("), 1)
        self.assertEqual(body.count("under_frame_draw();"), 1)
        for name in ("op1f_under_frame", "op1f_under_wanted"):     # weak: a base without the unit runs as before
            self.assertRegex(cards, r'extern "C" \w+ %s\([^)]*\) OP1F_NAMED\("%s"\) __attribute__\(\(weak\)\);' % (name, name))
        self.assertIn('extern "C" u32 op1f_under_hold OP1F_NAMED("op1f_under_hold");', cards)

    def test_the_loop_holds_the_stock_popups_and_keeps_the_page_path(self):
        cards = load("module", "build_r6d_cards.cpp")
        loop = between(cards, 'extern "C" void op1f_popups_loop(void* screen, u32 time, u32 render) {', "\n}\n")
        stock = between(loop, "u32 shown = RD32(CURRENT_SCREEN);", "if (op1f_hold_left(")
        for s in ("if (shown != (u32)PAGE_SCREEN) {", "op1f_under_hold != 0", "for (u32 number = (u32)NOTICE_SCREEN; number <= (u32)LAST_SCREEN; ++number) {",
                  "if (number == (u32)PAGE_SCREEN || number <= shown) break;", "held.under = frame + 1u;", "((RenderFn)render)(screen, time);"):
            self.assertIn(s, stock, s)
        page = loop[loop.index("if (op1f_hold_left("):]
        self.assertIn("for (u32 number = (u32)HELD_FIRST; number <= (u32)LAST_SCREEN; ++number) {", page)   # 60 to 85 over a page, as before
        self.assertNotIn("NOTICE_SCREEN", page)
        draw = between(cards, "static OP1F_APART u32 held_draw(u32 page) {", "\n}\n")
        self.assertLess(draw.index("return under_draw(0);"), draw.index("on |= 1u << (h->number - (u32)HELD_FIRST);"))
        under = between(cards, "static OP1F_APART u32 under_draw(u32 said) {", "\n}\n")
        self.assertIn("on |= 1u << (h->number - (u32)NOTICE_SCREEN);", under)
        self.assertEqual(len(re.findall(r"STOCK_LOG\(\d, LOG_FILE, 57,", cards)), 1)
        self.assertIn("under paint: the unit's own popup of screen %u drawn over the paint under it; %u time(s) since the start", under)

    def test_the_stub_reads_the_ask(self):
        stub = load("module", "build_r6d_popups.s")
        place = between(stub, "op1f_popups_place:", ".size op1f_popups_place")
        in_order(self, place, ["CC = R3 == R2;", "IF CC JUMP .Lpage;", "P0.H = op1f_under_hold;", "P0.L = op1f_under_hold;",
                               "R3 = [P0];", "CC = R3 == 0;", "IF !CC JUMP .Lpage;", "JUMP (P1);", ".Lpage:", "CALL op1f_popups_loop;"])
        # The way to the render writes only the loop's two and R2, R3, P0 and CC (the stub's comment says why).
        way = place[:place.index(".Lpage:")]
        written = set()
        for line in way.splitlines()[1:]:
            code = line.split("/*")[0].strip()
            m = re.match(r"([A-Z][A-Z0-9.]*)\s*=", code)
            if m:
                written.add(m.group(1))
        self.assertEqual(written, {"R6.L", "P1", "P0.H", "P0.L", "R3", "R2", "CC"})
        data = stub[stub.index(".section .data"):]
        self.assertIn(".global op1f_under_hold", data)
        self.assertRegex(data, r"op1f_under_hold:\n    \.long 0\n")
        self.assertIn("fourteen", stub)

    def test_the_pages(self):
        # docs/base.md and docs/packs.md are written by another hand at the same time as this piece
        self.assertIn("### Base 73: paint under the unit's notices", load("docs", "base.md"))
        self.assertIn("`op1f_under_1` (base 73)", load("docs", "packs.md"))


if __name__ == "__main__":
    unittest.main()
