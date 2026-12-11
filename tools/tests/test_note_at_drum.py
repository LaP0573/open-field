"""Base 69, op1f_note_on_at on the drum (module/build_r6_seq.cpp): the tree's side: the mark exported beside the call,
the header's declaration, the source's constant, and level 5's page that names the base and the mark."""
import json
import os
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


class NoteAtDrum(unittest.TestCase):
    def test_the_base_offers_it(self):
        recipe = load("packs", "base.json")
        for name in ("op1f_note_on_at", "op1f_note_at_1", "op1f_note_at_drum_1"):
            self.assertIn(name, recipe["exports"])
        header = load("module", "build_r6e_card.h")
        self.assertIn('extern "C" const unsigned op1f_note_at_drum_1 OP1F_NAMED("op1f_note_at_drum_1");', header)
        self.assertIn("// Base 69: op1f_note_on_at on the drum.", header)
        source = load("module", "build_r6_seq.cpp")
        self.assertIn('extern "C" const unsigned op1f_note_at_drum_1 OP1F_NAMED("op1f_note_at_drum_1");', source)
        self.assertIn("const unsigned op1f_note_at_drum_1 = 1;", source)

    def test_the_semitones_go_in_the_note_on(self):
        source = load("module", "build_r6_seq.cpp")
        self.assertIn("int semitones = at && host != 0u ? drum_semitones(cents) : 0;", source)
        self.assertIn("STOCK_NOTE_ON((int)note, (int)velocity, 0, (int)pitch, semitones, 0, (int)quiet);", source)
        self.assertNotIn("(at && host != 0u)) return 0;", source)

    def test_level_5_says_it(self):
        page = load("docs", "level-5.md")
        row = next(line for line in page.splitlines() if line.startswith("| `op1f_note_on_at("))
        self.assertIn("base 69", row)
        self.assertIn("`op1f_note_at_drum_1`", row)
        bend = next(line for line in page.splitlines() if line.startswith("| `op1f_note_bend("))
        self.assertIn("Always returns `0` on the drum", bend)
        self.assertIn("| 69 |", load("docs", "base.md"))


if __name__ == "__main__":
    unittest.main()
