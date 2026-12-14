"""The watchdog (module/build_r6d_cards.cpp): a unit whose display thread stops drawing for 4 s resets itself.

The tree's side, read from the sources (the registers are the processor's, so nothing of it runs on the PC): the
registers and the count, the kick at every frame before any pack's frame function, on only 15 s after the start and
while the disk mode is closed, the power popup down and the door idle, the reset register said at the first frame and
cleared, the door's idle answer, and the test spin left out of a normal build.

  python -I -m unittest discover -s tools/tests -p "test_watchdog.py"
"""
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def between(text, start, end):
    at = text.index(start)
    return text[at:text.index(end, at + len(start))]


class Watchdog(unittest.TestCase):
    def setUp(self):
        self.cards = load("module", "build_r6d_cards.cpp")

    def test_the_registers_and_the_count(self):
        for word in ("WDOG_CTL = 0x20046000u", "WDOG_CNT = 0x20046004u", "WDOG_STAT = 0x20046008u", "WDOG_DISABLED = 0xad0u",
                     "RCU_CTL = 0x20000000u", "RCU_STAT = 0x20000004u", "RCU_SRSTREQEN = 1u << 8", "RCU_SSRST = 1u << 2",
                     "SEC_FCTL = 0x20004010u", "SEC_SCTL_0 = 0x20004800u", "SEC_WDOG = 3",
                     "WDOG_MS = 4000, WDOG_AFTER_MS = 15000, WDOG_COUNT = WDOG_MS * (CYCLES_PER_MS / 4)"):
            self.assertIn(word, self.cards, word)

    def test_kicked_each_frame_on_only_when_safe(self):
        frame = between(self.cards, "static inline void wdog_frame(u32 ms) {", "\n}\n")
        self.assertIn("wdog_said();", frame)                                    # the first frame says the reset register
        self.assertIn("ms >= (u32)WDOG_AFTER_MS && RD32(DISK_OPEN) == 0 && RD8(POWER_POPUP_SHOWN) == 0 && op1f_door_idle()", frame)
        self.assertIn("WR32(WDOG_STAT, 0);", frame)
        self.assertIn("WR32(WDOG_CTL, WDOG_DISABLED);", frame)
        work = self.cards[self.cards.index('extern "C" void op1f_cards_frame() {'):]
        self.assertLess(work.index("wdog_frame(state.ms);"), work.index("card->frame(&now);"))
        self.assertEqual(self.cards.count("wdog_frame(state.ms);"), 1)

    def test_line_67_said_only_when_settled(self):
        frame = between(self.cards, "static inline void wdog_frame(u32 ms) {", "\n}\n")
        start = between(self.cards, "static OP1F_APART void wdog_start() {", "\n}\n")
        self.assertIn("WDOG_SAY_MS = 1000,", self.cards)
        self.assertNotIn('"watchdog: on', start)                              # not at every start: the door flips idle / busy
        self.assertIn("wdog_start();\n        wdog_on_at = ms;", frame)
        on = frame.index("if (!wdog_told && ms - wdog_on_at >= (u32)WDOG_SAY_MS) {")
        self.assertLess(frame.index("WR32(WDOG_STAT, 0);"), on)               # the kick itself not held back
        self.assertLess(on, frame.index('"watchdog: on'))
        off = frame.index("if (wdog_told) {")
        self.assertLess(frame.index("WR32(WDOG_CTL, WDOG_DISABLED);"), off)   # still off at once
        self.assertLess(off, frame.index('"watchdog: off'))
        self.assertEqual(frame.count('"watchdog: on'), 1)
        self.assertEqual(frame.count('"watchdog: off'), 1)

    def test_the_reset_register_said_and_cleared(self):
        said = between(self.cards, "static OP1F_APART void wdog_said() {", "\n}\n")
        self.assertIn("if (rcu & RCU_SSRST) WR32(RCU_STAT, RCU_SSRST);", said)

    def test_refused_unless_the_fault_path_is_free(self):
        start = between(self.cards, "static OP1F_APART void wdog_start() {", "\n}\n")
        for why in ("the SEC is off", "a fault is active", "another source is a fault", "source 3 is in use", "SCLK0 is not CCLK / 4"):
            self.assertIn(why, start)
        self.assertLess(start.index("if (why) {"), start.index("WR32(RCU_BCODE"))

    def test_the_door_says_idle_and_the_spin_is_a_test_build_s(self):
        door = load("module", "build_r4c_door.cpp")
        self.assertIn('extern "C" int op1f_door_idle() { return said_state() == IDLE; }', door)
        self.assertTrue(re.search(r"#define OP1F_WDOG_TEST_SPIN 0\b", self.cards))


if __name__ == "__main__":
    unittest.main()
