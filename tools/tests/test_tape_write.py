"""The base's write into a tape track (module/build_b72_tape_write.cpp, base 72) on the PC: tools/tests/host/
tape_write_test.cpp, with the capture whose state it asks (module/build_b71_tape_capture.cpp), built once for a 32-bit
target and run, every case in that one program. Built with emscripten and node where both are at hand, else with Visual
Studio's compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also the tree's side: the
names exported, the source listed, the header's declarations, the key turn's call, the firmware's calls described."""
import json
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "tape_write_test.cpp")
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
        js = os.path.join(out, "tape_write_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:tape_write_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "tape_write_test.exe")], capture_output=True, text=True, errors="replace")


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


NAMES = ("op1f_tape_write", "op1f_tape_write_state", "op1f_tape_write_end", "op1f_tape_write_1")
# The firmware's calls the write makes, each described on the page of the firmware's functions.
CALLS = ("0x8f00bfbc", "0x8f01f6b8", "0x8fca825a", "0x8fca8272", "0x8fc23128", "0x8fc231a4", "0x8f01f728", "0x8fc218f8", "0x8fc2337c")


class TapeWrite(unittest.TestCase):
    def test_the_write_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("tape write host test: ok", done.stdout)

    def test_the_base_offers_it(self):
        recipe = load("packs", "base.json")
        for name in NAMES:
            self.assertIn(name, recipe["exports"])
        for inner in ("op1f_tape_write_turn", "op1f_tape_capture_busy", "op1f_tape_write_busy"):
            self.assertNotIn(inner, recipe["exports"])                      # the base's own calls between its units
        sources = recipe["sources"]
        self.assertIn("module/build_b72_tape_write.cpp", sources)
        self.assertEqual(sources.index("module/build_b72_tape_write.cpp"), sources.index("module/build_b71_tape_capture.cpp") + 1)
        header = load("module", "build_r6e_card.h")
        self.assertIn('extern "C" const char op1f_tape_write_1 OP1F_NAMED("op1f_tape_write_1");', header)   # strong: a pack adds the weak
        self.assertIn("int op1f_tape_write(const Op1fCard* card, const Op1fTapeWrite* write)", header)
        self.assertIn("int op1f_tape_write_state(const Op1fCard* card)", header)
        self.assertIn("void op1f_tape_write_end(const Op1fCard* card)", header)
        self.assertIn("enum { OP1F_TAPE_WRITE_REFUSED = 1, OP1F_TAPE_WRITE_BUSY = 2 };", header)
        self.assertLess(header.index("// Base 71: the tape's place and a capture"), header.index("// Base 72: a write into a tape track"))

    def test_the_places_it_rides(self):
        sounds = load("module", "build_b55_sounds.cpp")
        turn = sounds[sounds.index("extern \"C\" void op1f_sounds_key_turn() {"):]
        turn = turn[:turn.index("\n}\n")]
        self.assertEqual(turn.count("op1f_tape_write_turn();"), 1)          # once, at every key turn
        capture = load("module", "build_b71_tape_capture.cpp")
        self.assertIn('extern "C" int op1f_tape_capture_busy(void) {', capture)
        self.assertIn("} else if (op1f_tape_write_busy()) {", capture)              # a capture's take: one at a time
        unit = load("module", "build_b72_tape_write.cpp")
        self.assertIn("STOCK_WRITE_WAKE();", unit)
        self.assertIn('extern "C" int op1f_tape_write_busy(void) {', unit)

    def test_the_firmware_s_calls_are_described(self):
        words = load("profiles", "op1f-1.7.3-interfaces.json")["functions"]
        page = load("docs", "firmware-interfaces.md")
        unit = load("module", "build_b72_tape_write.cpp")
        for address in CALLS:
            self.assertIn(address + "u)", unit)
            self.assertIn(address, words)
            self.assertIn("| `%s` |" % address, page)


if __name__ == "__main__":
    unittest.main()
