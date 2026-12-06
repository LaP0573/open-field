"""The base's extra sounds (module/build_b59_extra.cpp, base 59) held to their own statements: the names the base
exports, the header's block "Base 59: extra sounds" in module/build_r6e_card.h, the numbers in
module/build_b59_extra_limits.h, the places in both profiles, the pages and the examples. The part's audio runs the
firmware's own render and cannot run on a computer, so this test reads files only: no compiler, no other program.

  python -I -m unittest discover -s tools/tests -p "test_extra_sounds.py"
"""
import json
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
NAMES = ("op1f_extra_1", "op1f_extra_join", "op1f_extra_note_on", "op1f_extra_note_off", "op1f_extra_stop",
         "op1f_extra_lost", "op1f_extra_state", "op1f_extra_engine_twice", "op1f_extra_now")
INNER = ("op1f_extra_guard", "op1f_extra_load", "op1f_door_installing", "op1f_effects_extra_dry")
PLACES = {"0x11a05f84": "op1f_extra_stub", "0x11a05f7c": "op1f_extra_drum_stub"}
PROFILES = ("op1f-1.7.3.json", "op1f-1.7.3-n2.json")


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


def between(text, start, end):
    """The text from the line `start` begins to the next `end` (or the end of the text)."""
    at = text.index(start)
    stop = text.find(end, at + len(start))
    return text[at:] if stop < 0 else text[at:stop]


def block():
    """The header's block of the part: from its first line to the next part's."""
    return between(load("module", "build_r6e_card.h"), "// Base 59: extra sounds", "// Base 57:")


def section():
    """docs/base.md's section of the part, to the next heading of its level."""
    return between(load("docs", "base.md"), "### Base 59: extra sounds", "\n### ")


def limits():
    """The names and numbers of module/build_b59_extra_limits.h's enum (a value may name one before it, plus a number)."""
    text = load("module", "build_b59_extra_limits.h")
    found = {}
    for name, value in re.findall(r"^\s*(OP1F_\w+)\s*=\s*([^,/\n]+?)\s*,?\s*(?://|$)", text, re.M):
        parts = [p.strip() for p in value.split("+")]
        found[name] = sum(found[p] if p in found else int(p, 0) for p in parts)
    return found


def why_numbers(text):
    return {name: int(n) for name, n in re.findall(r"\b(OP1F_EXTRA_WHY_\w+)\s*=\s*(\d+)", text)}


class ExtraSounds(unittest.TestCase):
    def test_the_base_exports_the_part_and_nothing_inner(self):
        """base.json exports the part's nine names and no other op1f_extra name, lists the unit's two sources, and keeps
        the base's inner words to itself."""
        recipe = load("packs", "base.json")
        exports = recipe["exports"]
        self.assertEqual(sorted(e for e in exports if e.startswith("op1f_extra")), sorted(NAMES))
        for name in NAMES:
            self.assertEqual(exports.count(name), 1, name)
        for name in INNER:
            self.assertNotIn(name, exports)
        self.assertEqual([e for e in exports if e.startswith("op1f_engines_twice")], [])
        for source in ("module/build_b59_extra.cpp", "module/build_b59_extra.s"):
            self.assertIn(source, recipe["sources"])

    def test_the_header_and_the_pages_name_every_export(self):
        """Each exported name is declared in the header's block under its own name, the block declares no name the
        base does not export, docs/base.md's section names each, and docs/packs.md names the mark."""
        text = block()
        for name in NAMES:
            self.assertIn('OP1F_NAMED("%s")' % name, text, name)
        self.assertEqual(sorted(set(re.findall(r'OP1F_NAMED\("(\w+)"\)', text))), sorted(NAMES))
        self.assertIn('extern "C" const char op1f_extra_1 OP1F_NAMED("op1f_extra_1");', text)   # strong: a pack adds the weak
        page = section()
        for name in NAMES:
            self.assertIn(name, page, name)
        self.assertIn("op1f_extra_1", load("docs", "packs.md"))

    def test_the_notes_of_other_levels_point_at_the_section(self):
        """The level pages and the layers page that speak of the extras link to docs/base.md's section."""
        for page in ("level-5.md", "level-6.md", "level-8.md", "level-9.md", "layers.md"):
            self.assertIn("base.md#base-59-extra-sounds", load("docs", page), page)

    def test_every_reason_has_words_in_the_log(self):
        """The OP1F_EXTRA_WHY_* numbers are distinct and lie in 1 to 12; the unit's table of words has one entry for
        each number up to its highest, words for every reason and "-" for every number no reason uses. The three
        `how` values are 1, 2, 3."""
        text = block()
        why = why_numbers(text)
        self.assertGreater(len(why), 0)
        self.assertEqual(len(set(why.values())), len(why), why)
        for name, n in why.items():
            self.assertTrue(1 <= n <= 12, (name, n))
        unit = load("module", "build_b59_extra.cpp")
        most = int(re.search(r"\bWHY_MOST\s*=\s*(\d+)", unit).group(1))
        self.assertEqual(most, max(why.values()))
        table = re.search(r"WHY_WORDS\[WHY_MOST \+ 1\]\s*=\s*\{(.*?)\};", unit, re.S).group(1)
        words = re.findall(r'"([^"]*)"', table)
        self.assertEqual(len(words), most + 1)
        self.assertEqual(words[0], "none")
        used = set(why.values())
        for n in range(1, most + 1):
            if n in used:
                self.assertNotEqual(words[n], "-", "reason %d has no words" % n)
            else:
                self.assertEqual(words[n], "-", "number %d is no reason but has words: %r" % (n, words[n]))
        for name in why:                                    # the unit's own names stand on the interface's numbers
            self.assertIn("= %s," % name, unit, name)
        how = {name: int(n) for name, n in re.findall(r"\b(OP1F_EXTRA_(?:REFUSED|LET_GO|MISSED))\s*=\s*(\d+)", text)}
        self.assertEqual(how, {"OP1F_EXTRA_REFUSED": 1, "OP1F_EXTRA_LET_GO": 2, "OP1F_EXTRA_MISSED": 3})

    def test_the_records_sizes(self):
        """Op1fExtraLost is four single bytes; Op1fExtraState is 60 bytes counted from its fields, as its comment and
        docs/base.md say."""
        text = block()
        lost = re.search(r"struct Op1fExtraLost \{ unsigned char ([^;]+); \};\s*// (\d+) bytes", text)
        self.assertIsNotNone(lost)
        self.assertEqual(len([f for f in lost.group(1).split(",") if f.strip()]), 4)
        self.assertEqual(lost.group(2), "4")
        body = re.search(r"struct Op1fExtraState \{(.*?)\n\};", text, re.S).group(1)
        fields = re.findall(r"^\s*(unsigned|int)\s+(\w+)(?:\[(\d+)\])?;", body, re.M)
        code = re.sub(r"//[^\n]*", "", body)
        self.assertEqual(len(fields), code.count(";"), "a field of another form")
        size = 4 * sum(int(n) if n else 1 for _, _, n in fields)
        self.assertEqual(size, 60)
        self.assertIn("this record's size, %d in base 59" % size, body)
        self.assertIn("`bytes` is the record's size, %d in base 59" % size, section())

    def test_the_limits(self):
        """Two extras (the header, the page and the state record's `most`); the room under the budget under the cut
        under the block; 8 packs may join; the longest echo tail the pages give is what the longest ring makes."""
        n = limits()
        self.assertEqual(n["OP1F_EXTRAS"], 2)
        text, page = block(), section()
        self.assertIn("up to two such", text)
        self.assertIn("up to two at once", page)
        self.assertIn("Two extras at once", text)
        self.assertIn("Two extras at once", page)
        self.assertIn("how many extras sound at once (%d)" % n["OP1F_EXTRAS"], text)
        self.assertIn("`most` is how many extras sound at once, %d" % n["OP1F_EXTRAS"], page)
        self.assertLess(n["OP1F_EXTRA_ROOM"], n["OP1F_EXTRA_BUDGET"])
        self.assertLess(n["OP1F_EXTRA_BUDGET"], n["OP1F_EXTRA_CUT"])
        self.assertLess(n["OP1F_EXTRA_CUT"], n["OP1F_EXTRA_BLOCK"])
        self.assertEqual(n["OP1F_EXTRA_LINES"], n["OP1F_EXTRAS"] + 1)
        packs = int(re.search(r"OP1F_EXTRA_PACKS = (\d+)", text).group(1))
        self.assertEqual(packs, 8)
        self.assertIn("`OP1F_EXTRA_PACKS` (%d) packs" % packs, page)
        longest = max(n["OP1F_EXTRA_FX_BLOCKS"], n["OP1F_EXTRA_RING_BLOCKS"])
        tail = "%.1f s" % (longest * 64 / 44100.0)
        self.assertIn("echo tail is %s at most" % tail, text)
        self.assertIn("echo tail lasts %s at most" % tail, page)
        self.assertIn("such a ring's longest: %s" % tail, load("module", "build_b59_extra_limits.h"))

    def test_the_two_places(self):
        """The synth's and the drum's render calls stand in both profiles with the same length and sums and the
        same stubs, the stubs are in module/build_b59_extra.s, and docs/changes.md names both."""
        seen = {}
        for profile in PROFILES:
            d = load("profiles", profile)
            for place, stub in PLACES.items():
                patches = [p for p in d["patches"] if p["address"] == place]
                self.assertEqual(len(patches), 1, (profile, place))
                self.assertEqual((patches[0]["length"], patches[0]["group"]), (8, "base"), (profile, place))
                seen.setdefault(place, set()).add(patches[0]["sum"])
                entries = [e for t in d["tables"] if t["part"] == "base" for e in t["entries"] if e["address"] == place]
                self.assertEqual(len(entries), 1, (profile, place))
                self.assertEqual((entries[0]["form"], entries[0]["target"]), ("call", stub), (profile, place))
        for place, sums in seen.items():
            self.assertEqual(len(sums), 1, (place, sums))
        stubs = load("module", "build_b59_extra.s")
        changes = load("docs", "changes.md")
        for place, stub in PLACES.items():
            self.assertIn(".global %s\n" % stub, stubs)
            self.assertIn("%s:\n" % stub, stubs)
            self.assertIn("| `%s` | a call | `%s` |" % (place, stub), changes)

    def test_the_examples(self):
        """duet declares every name of the part it uses as a weak name and uses none the base does not export; its
        recipe is level 5 with one ask of the notes heard. pluck declares op1f_extra_engine_twice weak and calls it
        once its address is not 0; fold does not name it."""
        duet = load("examples", "duet", "duet.cpp")
        used = set(re.findall(r"\bop1f_extra_\w+", duet))
        self.assertTrue(used)
        self.assertEqual(sorted(used - set(NAMES)), [])
        for name in used:
            self.assertRegex(duet, r'(?m)^extern "C" [^\n]*OP1F_NAMED\("%s"\) __attribute__\(\(weak\)\);$' % name)
        readme = load("examples", "duet", "README.md")
        self.assertEqual(sorted(set(re.findall(r"\bop1f_extra_\w+", readme)) - set(NAMES)), [])
        recipe = load("examples", "duet", "recipe.json")
        self.assertEqual(recipe["card"]["level"], 5)
        self.assertEqual([a["kind"] for a in recipe["card"]["asks"]], ["notes"])
        pluck = load("examples", "pluck", "pluck.cpp")
        self.assertIn('extern "C" int op1f_extra_engine_twice(const Op1fCard* card, const char* name) '
                      'OP1F_NAMED("op1f_extra_engine_twice") __attribute__((weak));', pluck)
        self.assertRegex(pluck, r"&op1f_extra_engine_twice != 0\)[^\n]*op1f_extra_engine_twice\(&op1f_card_pluck,")
        self.assertNotIn("op1f_extra_engine_twice", load("examples", "fold", "fold.cpp"))


if __name__ == "__main__":
    unittest.main()
