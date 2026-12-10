"""Base 68, a part of a file (module/build_b68_read_part.cpp): tools/tests/host/read_part_test.cpp built once for a
32-bit target and run (emscripten and node; skipped where they are not at hand), and the tree's side: the names
exported, the source listed, the header's declarations."""
import json
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(ROOT, "tools", "tests", "host", "read_part_test.cpp")


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


class ReadPart(unittest.TestCase):
    def test_the_part_read_on_the_pc(self):
        if not (shutil.which("em++") and shutil.which("node")):
            self.skipTest("needs em++ and node")
        with tempfile.TemporaryDirectory() as out:
            js = os.path.join(out, "read_part_test.js")
            subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
            done = subprocess.run(["node", js], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("all read part cases passed", done.stdout)

    def test_the_base_offers_it(self):
        recipe = load("packs", "base.json")
        for name in ("op1f_read_part", "op1f_read_part_1"):
            self.assertIn(name, recipe["exports"])
        self.assertIn("module/build_b68_read_part.cpp", recipe["sources"])
        header = load("module", "build_r6e_card.h")
        self.assertIn('extern "C" int op1f_read_part(const Op1fCard* card, unsigned folder, const char* name, unsigned offset, void* buffer, unsigned bytes) OP1F_NAMED("op1f_read_part");', header)
        self.assertIn('extern "C" const unsigned op1f_read_part_1 OP1F_NAMED("op1f_read_part_1");', header)
        self.assertIn("enum { OP1F_READ_PART_FRAME = 256 << 10 };", header)


if __name__ == "__main__":
    unittest.main()
