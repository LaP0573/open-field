"""The base's tape view (module/build_r48_tape_view.cpp, base 55) on the PC: tools/tests/host/tape_view_test.cpp built
once for a 32-bit target and run, every case in that one program. With em++ and node, as the tree's other host tests;
else with a clang++ that builds for a 32-bit target (on Windows, Visual Studio's). Skipped where none is at hand. Also
the tree's side: the names exported, the source listed, the header's declarations."""
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
TEST = os.path.join(HOST, "tape_view_test.cpp")


def clang():
    """A clang++ and its flags for a 32-bit program this PC runs, or None."""
    found = shutil.which("clang++")
    if not found and sys.platform == "win32":
        for root in (os.environ.get("ProgramFiles(x86)"), os.environ.get("ProgramFiles")):
            if root:
                hits = sorted(glob.glob(os.path.join(root, "Microsoft Visual Studio", "*", "*", "VC", "Tools", "Llvm", "bin", "clang++.exe")))
                if hits:
                    found = hits[-1]
                    break
    if not found:
        return None
    return [found, "--target=i686-pc-windows-msvc"] if sys.platform == "win32" else [found, "-m32"]


def build_and_run(out):
    flags = ["-std=c++11", "-DOP1F_HOST", "-I", os.path.join(ROOT, "module"), TEST]
    if shutil.which("em++") and shutil.which("node"):
        js = os.path.join(out, "tape_view_test.js")
        subprocess.run(["em++"] + flags + ["-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    compiler = clang()
    if not compiler:
        return None
    exe = os.path.join(out, "tape_view_test.exe")
    built = subprocess.run(compiler + flags + ["-o", exe], capture_output=True, text=True)
    if built.returncode:
        raise AssertionError(built.stderr)
    return subprocess.run([exe], capture_output=True, text=True)


class TapeView(unittest.TestCase):
    def test_the_record_and_its_rules_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or a clang++ for a 32-bit target")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("tape view host test: ok", done.stdout)

    def test_the_base_offers_it(self):
        with open(os.path.join(ROOT, "packs", "base.json"), encoding="utf-8") as f:
            recipe = json.load(f)
        for name in ("op1f_tape_view", "op1f_tape_view_say", "op1f_tape_view_column", "op1f_tape_view_at", "op1f_tape_view_1"):
            self.assertIn(name, recipe["exports"])
        self.assertIn("module/build_r48_tape_view.cpp", recipe["sources"])
        with open(os.path.join(ROOT, "module", "build_r6e_card.h"), encoding="utf-8") as f:
            header = f.read()
        self.assertIn("const Op1fTapeView* op1f_tape_view(void)", header)
        self.assertIn("int op1f_tape_view_say(const Op1fCard* card, unsigned parts, const Op1fTapeView* view)", header)
        self.assertIn("enum { OP1F_TAPE_VIEW_ROWS = 1, OP1F_TAPE_VIEW_TIME = 2 };", header)
        with open(os.path.join(ROOT, "module", "build_r6d_cards.cpp"), encoding="utf-8") as f:
            self.assertIn("if (&op1f_tape_view_tick != 0) op1f_tape_view_tick();", f.read())
        self.assertIn('extern "C" const char op1f_tape_view_1 OP1F_NAMED("op1f_tape_view_1");', header)   # strong: a pack adds the weak
        self.assertIn("int op1f_tape_view_column(unsigned frame, unsigned place, int* column)", header)
        self.assertIn("unsigned op1f_tape_view_at(int column, unsigned place)", header)


if __name__ == "__main__":
    unittest.main()
