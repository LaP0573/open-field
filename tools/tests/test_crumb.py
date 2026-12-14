"""The crumb (module/build_crumb.h): which call into a pack was running when the unit last stopped answering.

The header on the PC (a word and its complement: whole, half kept, nothing stored while the crumb is off), built with
the first C++ compiler at hand (em++ and node, or clang++ / g++), skipped where there is none; and the tree's side: the
place is the last 64 KiB block of the heap's reserve, which the heap no longer hands out, each audio call's crumb is
set outside its measured cycles, the frame call and the calls' records keep theirs, the first frame says and renews.

  python -I -m unittest discover -s tools/tests -p "test_crumb.py"
"""
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MODULE = os.path.join(ROOT, "module")

HARNESS = r"""
#include <stdio.h>
#include "build_crumb.h"
int main() {
    unsigned v = 0;
    for (unsigned i = 0; i < (unsigned)CRUMB_WORDS; ++i) crumb_put(i, 0);
    crumb_put(CRUMB_MAGIC, (unsigned)CRUMB_MAGIC_WORD);
    if (!crumb_get(CRUMB_MAGIC, &v) || v != (unsigned)CRUMB_MAGIC_WORD) return 1;
    crumb_set(CRUMB_AUDIO, (unsigned)CRUMB_AUDIO_EFFECT << 16 | 3u);
    if (!crumb_get(CRUMB_AUDIO, &v) || v != (2u << 16 | 3u)) return 2;
    CRUMB_AT[2u * CRUMB_AUDIO] = 7u;                    // a word whose complement was not written: not whole
    if (crumb_get(CRUMB_AUDIO, &v)) return 3;
    op1f_crumb_on = 0;                                  // before the first frame: nothing stored
    crumb_set(CRUMB_FRAME_CALL, 5u);
    if (!crumb_get(CRUMB_FRAME_CALL, &v) || v != 0) return 4;
    printf("crumb host test: ok\n");
    return 0;
}
"""


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


class CrumbOnThePc(unittest.TestCase):
    def test_a_word_is_whole_half_kept_or_not_stored(self):
        with tempfile.TemporaryDirectory() as out:
            source = os.path.join(out, "crumb_test.cpp")
            with open(source, "w", encoding="utf-8") as f:
                f.write(HARNESS)
            if shutil.which("em++") and shutil.which("node"):
                program = os.path.join(out, "crumb_test.js")
                build, run = ["em++", "-std=c++11", "-I", MODULE, source, "-o", program], ["node", program]
            else:
                compiler = shutil.which("clang++") or shutil.which("g++")
                if not compiler:
                    self.skipTest("needs em++ and node, or clang++ or g++")
                program = os.path.join(out, "crumb_test.exe" if os.name == "nt" else "crumb_test")
                build, run = [compiler, "-std=c++11", "-I", MODULE, source, "-o", program], [program]
            built = subprocess.run(build, capture_output=True, text=True, errors="replace")
            self.assertEqual(built.returncode, 0, "the harness does not build:\n" + built.stdout[-4000:] + built.stderr[-4000:])
            done = subprocess.run(run, capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("crumb host test: ok", done.stdout)


class CrumbInTheTree(unittest.TestCase):
    def test_the_place_is_the_reserve_s_last_block(self):
        crumb, heap = load("module", "build_crumb.h"), load("module", "build_r31_heap.cpp")
        self.assertIn("#define CRUMB_AT ((volatile unsigned*)0x8bff0000u)", crumb)
        self.assertIn("RESERVE_FROM = 0x8a00u << 16;", heap)
        self.assertIn("RESERVE_BYTES = (32u << 20) - (64u << 10)", heap)
        self.assertEqual(0x8a000000 + (32 << 20) - (64 << 10), 0x8bff0000)

    def test_each_audio_call_s_crumb_is_outside_its_measure(self):
        for name, kind, call in (("build_r5_stages.cpp", "STAGE", "s->process(&block);"),
                                 ("build_r6d_effects.cpp", "EFFECT", "e->table->process(&block.block);"),
                                 ("build_r6d_engines.cpp", "ENGINE", "e->table->render(&block);")):
            text = load("module", name)
            self.assertIn('#include "build_crumb.h"', text, name)
            at = text.index("crumb_set(CRUMB_AUDIO, (u32)CRUMB_AUDIO_%s << 16" % kind)
            part = text[at:text.index("crumb_set(CRUMB_AUDIO, 0);", at)]
            steps = [part.index(s) for s in ("u32 began = cycles_now();", call, "u32 took = cycles_now() - began;")]
            self.assertEqual(steps, sorted(steps), name)

    def test_the_cards_unit_keeps_and_says_it(self):
        cards = load("module", "build_r6d_cards.cpp")
        self.assertIn("volatile unsigned op1f_crumb_on = 0;", cards)
        loop = cards[cards.index('extern "C" void op1f_cards_frame() {'):]
        self.assertLess(loop.index("crumb_frame(now.frame, now.ms, now.screen);"), loop.index("card->frame(&now);"))
        self.assertTrue(re.search(r"crumb_set\(CRUMB_FRAME_CALL, i \+ 1u\);[^\n]*\n\s*card->frame\(&now\);\n\s*crumb_set\(CRUMB_FRAME_CALL, 0\);", loop))
        frame = cards[cards.index("static inline void crumb_frame("):]
        said, renewed, on = frame.index("crumb_said();"), frame.index("crumb_put(CRUMB_MAGIC, (u32)CRUMB_MAGIC_WORD);"), frame.index("op1f_crumb_on = 1;")
        self.assertLess(said, renewed)
        self.assertLess(renewed, on)
        self.assertIn("crumb_set(CRUMB_CALL_IN,", cards)
        self.assertIn("crumb_set(CRUMB_CALL_OUT,", cards)


if __name__ == "__main__":
    unittest.main()
