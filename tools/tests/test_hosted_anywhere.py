"""Base 57's hosted page anywhere (op1f_rack_page_show), the tree's side: the header declares exactly the helper and its
mark under their names, the base's own declarations carry them, the base's recipe exports both and its sources define
them, and the docs name them. The behaviour (the page over the host's, the keys, the ends) is the unit's: an emulated
unit's round shows it."""
import json
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MODULE = os.path.join(ROOT, "module")


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


CALL = 'extern "C" int op1f_rack_page_show(const Op1fCard* card, unsigned which, int* words) OP1F_NAMED("op1f_rack_page_show");'
MARK = 'extern "C" const unsigned op1f_hosted_2 OP1F_NAMED("op1f_hosted_2");'


class HostedAnywhere(unittest.TestCase):
    def test_header_declares_the_call_and_the_mark(self):
        header = read("module", "build_r6e_card.h")
        self.assertEqual(header.count(CALL), 1)
        self.assertEqual(header.count(MARK), 1)
        section = header[header.index("// Base 57: a hosted page anywhere."):]
        self.assertIn(CALL, section)
        self.assertIn(MARK, section)
        for word in ("OP1F_NOT_HERE", "OP1F_BAD_NAME", "OP1F_NOT_NOW", "OP1F_HOSTED_PAGE_UP", "OP1F_HOSTED_PAGE_READY"):
            self.assertIn(word, section)
        self.assertLess(header.index("// Base 55: the tape view"), header.index("// Base 57: a hosted page anywhere."))

    def test_base_declarations(self):
        base = read("module", "build_r6d_base.h")
        self.assertEqual(base.count(CALL), 1)
        self.assertEqual(base.count(MARK), 1)
        self.assertIn('op1f_effects_hosted_show(Op1fStanding* out, unsigned* host) OP1F_NAMED("op1f_effects_hosted_show")', base)

    def test_sources_define_them(self):
        effects = read("module", "build_r6d_effects.cpp")
        cards = read("module", "build_r6d_cards.cpp")
        self.assertRegex(effects, r'extern "C" int op1f_rack_page_show\(const Op1fCard\* card, unsigned which, int\* words\) \{')
        self.assertRegex(effects, r"const u32 op1f_hosted_2 = 1;")
        self.assertRegex(effects, r'extern "C" int op1f_effects_hosted_show\(Op1fStanding\* out, unsigned\* host\) \{')
        self.assertRegex(cards, r'extern "C" unsigned op1f_cards_hosted_stands\(unsigned host\) \{')
        # each unit reaches the other's by a weak name, as base 44's hosted page does
        self.assertIn('extern "C" int __attribute__((weak)) op1f_effects_hosted_show(', cards)
        self.assertIn('extern "C" unsigned __attribute__((weak)) op1f_cards_hosted_stands(', effects)

    def test_recipe_exports_both(self):
        recipe = json.loads(read("packs", "base.json"))
        exports = recipe["exports"] if "exports" in recipe else [n for v in recipe.values() if isinstance(v, list) for n in v if isinstance(n, str)]
        for name in ("op1f_rack_page_show", "op1f_hosted_2", "op1f_rack_page", "op1f_hosted_1"):
            self.assertIn(name, exports)
        self.assertLess(exports.index("op1f_hosted_1"), exports.index("op1f_rack_page_show"))

    def test_docs_name_them(self):
        level8 = read("docs", "level-8.md")
        packs = read("docs", "packs.md")
        self.assertIn("`op1f_rack_page_show(card, which, words)`", level8)
        self.assertIn("`op1f_hosted_2`", level8)
        self.assertRegex(packs, r"`op1f_hosted_2` \(base 57, for `op1f_rack_page_show`\)")
        base = read("docs", "base.md")
        table = base[base.index("### After level 10"):base.index("### Base 55: the tape view")]
        self.assertRegex(table, r"\n\| 57 \| .*`op1f_rack_page_show`.* \| `op1f_hosted_2` \|\n")

    def test_the_log_says_the_host_stopped_asking(self):
        cards = read("module", "build_r6d_cards.cpp")
        self.assertIn('if (why == CLOSED_BY_HOST) return "its host stopped asking for it, or the effect left its place";', cards)
        # every line 8 of a close goes through closed_as, so a hosted page the base withdrew is said as its host's
        self.assertEqual(len(re.findall(r"closed_why\((?!closed_as\()", cards)), 1)   # the definition alone


if __name__ == "__main__":
    unittest.main()
