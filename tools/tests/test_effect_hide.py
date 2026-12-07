"""The base's effects hidden (module/build_b60_effect_hide.cpp, base 60) on the PC: tools/tests/host/effect_hide_test.cpp built
once for a 32-bit target and run, every case in that one program. Built with emscripten and node where both are at
hand, else with Visual Studio's compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also
the tree's side: the names exported, the sources listed, the header's declarations, the place in both profiles."""
import json
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "effect_hide_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")
PLACE = "0x8d4f135a"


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
        js = os.path.join(out, "effect_hide_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:effect_hide_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "effect_hide_test.exe")], capture_output=True, text=True, errors="replace")


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


class EffectHide(unittest.TestCase):
    def test_the_join_the_rows_and_the_answer_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("effect hide host test: ok", done.stdout)

    def test_the_base_offers_it(self):
        recipe = load("packs", "base.json")
        for name in ("op1f_effect_hide_join", "op1f_effect_hide_changed", "op1f_effect_shown", "op1f_effect_hide_1"):
            self.assertIn(name, recipe["exports"])
        for source in ("module/build_b60_effect_hide.cpp", "module/build_b60_effect_hide.s"):
            self.assertIn(source, recipe["sources"])
        header = load("module", "build_r6e_card.h")
        self.assertIn('extern "C" const char op1f_effect_hide_1 OP1F_NAMED("op1f_effect_hide_1");', header)   # strong: a pack adds the weak
        self.assertIn("typedef int (*Op1fEffectHideFn)(unsigned type);", header)
        self.assertIn("int op1f_effect_hide_join(const Op1fCard* card, Op1fEffectHideFn fn)", header)
        self.assertIn("void op1f_effect_hide_changed(void)", header)
        self.assertIn("int op1f_effect_shown(unsigned type)", header)
        self.assertIn("enum { OP1F_EFFECT_TYPES = 11, OP1F_EFFECT_HIDE_JOINS = 8 };", header)

    def test_the_place_in_both_profiles_and_the_table(self):
        for profile in ("op1f-1.7.3.json", "op1f-1.7.3-n2.json"):
            d = load("profiles", profile)
            patches = [p for p in d["patches"] if p["address"] == PLACE]
            self.assertEqual(len(patches), 1, profile)
            self.assertEqual((patches[0]["length"], patches[0]["group"]), (8, "base"), profile)
            entries = [e for t in d["tables"] if t["part"] == "base" for e in t["entries"] if e["address"] == PLACE]
            self.assertEqual(len(entries), 1, profile)
            self.assertEqual((entries[0]["form"], entries[0]["target"]), ("call", "op1f_effect_hide_stub"), profile)
        table = load("module", "build_r6d_base_table.s")
        self.assertEqual(table.count(", 0x8d4f135a, op1f_effect_hide_stub, "), 1)
        self.assertIn("    .long 0x00000012, 0x8d4f135a, op1f_effect_hide_stub, ", table)   # a call in DDR code, no trampoline

    def test_the_stub_reads_the_walk_before_it_moves_the_stack(self):
        stub = load("module", "build_b60_effect_hide.s")
        code = [l.split("/*")[0].strip() for l in stub.split("op1f_effect_hide_stub:", 1)[1].splitlines()]
        code = [l for l in code if l]
        push = code.index("[--SP] = RETS;")
        self.assertIn("R0 = [SP + 0x38];", code[:push])                      # the list's vector, on the walk's frame
        self.assertEqual(code[push + 1], "SP += -12;")
        tail = code[code.index(".Las_it_was:"):]
        self.assertEqual(tail[1:4], ["R0 = B[P5] (Z);", "R1 = [SP + 0x30];", "RTS;"])   # the firmware's loads, SP as it came


if __name__ == "__main__":
    unittest.main()
