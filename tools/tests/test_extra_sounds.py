"""The base's extra sounds (module/build_b59_extra.cpp, base 59) held to their own statements: the names the base
exports, the header's block "Base 59: extra sounds" in module/build_r6e_card.h, the numbers in
module/build_b59_extra_limits.h, the places in both profiles, the pages and the examples. The part's audio runs the
firmware's own render and cannot run on a computer; its packs' side (the queue, the stops, the rings of lost records)
runs on the PC in tools/tests/host/extra_sounds_test.cpp, built once for a 32-bit target and run, every case in that
one program: with emscripten and node where both are at hand, else with Visual Studio's compiler for x86 (found by
vswhere, or OP1F_VCVARSALL); skipped where neither is.

  python -I -m unittest discover -s tools/tests -p "test_extra_sounds.py"
"""
import json
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HARNESS = os.path.join(ROOT, "tools", "tests", "host", "extra_sounds_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")
NAMES = ("op1f_extra_1", "op1f_extra_join", "op1f_extra_note_on", "op1f_extra_note_off", "op1f_extra_stop",
         "op1f_extra_lost", "op1f_extra_state", "op1f_extra_engine_twice", "op1f_extra_now")
FIRST = ("op1f_extra_first",)                               # base 66: a sound that goes first
ALL = NAMES + FIRST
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


def first_block():
    """The header's block of base 66, a sound that goes first: from its first line to the next part's, or the header's end."""
    return between(load("module", "build_r6e_card.h"), "// Base 66: a sound that goes first", "\n// Base ")     # to the next part, or the end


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
    module = os.path.join(ROOT, "module")
    if shutil.which("em++") and shutil.which("node"):
        js = os.path.join(out, "extra_sounds_test.js")
        # 256 MiB: the linear memory reaches the block's time the harness writes at 0x0801b248 (map_block_took)
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-sINITIAL_MEMORY=268435456", "-I", module, HARNESS, "-o", js],
                       check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:extra_sounds_test.exe "%s" || exit /b 1\n'
                % (found, module, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "extra_sounds_test.exe")], capture_output=True, text=True, errors="replace")


_RUN = []


def harness_run():
    """The harness built and run once for the whole file (None when no compiler is at hand)."""
    if not _RUN:
        with tempfile.TemporaryDirectory() as out:
            _RUN.append(build_and_run(out))
    return _RUN[0]


class ExtraSounds(unittest.TestCase):
    def test_a_ring_that_overflowed_ends_the_packs_notes_on_the_pc(self):
        """More than 16 lost records unread and a note still held: the read answers OP1F_EXTRA_MISSED, and the pack's
        held, waiting and queued notes are let go as op1f_extra_stop lets them go (the same marks, the same counts);
        16 unread is no MISSED and no stop; another pack's notes stay."""
        done = harness_run()
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("extra sounds host test: ok", done.stdout)

    def test_the_pool_is_swapped_by_parts(self):
        """The engines' pool by parts, in the same run: for every engine type and the four ways of effect and LFO, the
        words swapped are the engine's part (its objects at its factory's stride and what it keeps past them), the
        effect's part only with an effect, the LFO's only with an LFO, the master's never; the whole pool for a type
        not in the table or a pack's engine. With no effect and no LFO: 36, 48 and 108 words of 791 for types 7, 8, 12
        (the whole pool's 791 fails it)."""
        done = harness_run()
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("pool words a block, no effect, no LFO: type 7 36, type 8 48, type 12 108 of 791", done.stdout)
        unit = load("module", "build_b59_extra.cpp")
        table = re.search(r"ENGINE_BYTES\[16\] = \{(.*?)\};", unit, re.S).group(1)
        sizes = [int(n) for n in re.findall(r"^\s*(\d+),", table, re.M)]
        self.assertEqual(len(sizes), 16)
        for size in sizes:
            self.assertTrue(size % 4 == 0 and size <= 1600, size)   # whole words, inside the engines' part

    def test_the_swap_lives_in_fast_memory(self):
        """The swap's hot words, each extra's store and list of sounding notes and the live sound's, are one record at
        0x08030000, the start of the part of L2 the firmware leaves alone: its parts end to end, 27,640 bytes for the
        four extras, under its 32 KiB limit. In the same run: the first busy block's emptying writes
        every word of an extra's store over a start's garbage and no other extra's, and the pool exchanged through the
        record moves the same words as through the PC's own arrays. The unit and docs/base.md tell packs to keep out."""
        done = harness_run()
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("hot record at 0x08030000: store_live 0 (4504), list_live 4504 (2560), extra i at 7064 + i x 5144 "
                      "(store 4504, list 640); 27640 bytes for 4 extras, 27640 for 4, limit 32768", done.stdout)
        unit = load("module", "build_b59_extra.cpp")
        self.assertIn("static const u32 HOT_AT = 0x08030000u;", unit)
        self.assertIn("static const u32 HOT_PART_END = 0x0803f000u;", unit)
        self.assertIn("HOT_LIMIT = 32768,", unit)
        self.assertIn("#define HOT ((Hot*)HOT_AT)", unit)
        self.assertIn("Packs must not touch it", unit)
        self.assertNotRegex(unit, r"static u32 (store_live|list_live)\[")   # no second copy outside the record
        page = section()
        self.assertIn("from `0x08030000`, 32 KiB at most (27,640 bytes with four extras)", page)
        self.assertIn("a pack must not read or write it", page)

    def test_the_room_of_a_note_on(self):
        """The guard's room for a note on, in the same run: an extra that rendered in the last block, sounds and is not
        fading asks its render's cost a voice sounding (dsynth's six voice bytes at 132,000 cycles: about 22,000, which
        a block of 450,000 still takes under the budget of 500,000, where the flat 60,000 does not; phase's one voice at
        60,000: 60,000; two at 87,500: 43,750), held at 8,000 at least and the guard's room at most; an idle extra, a
        ring, a fading extra and one that did not render ask the guard's room whole, a build a build's room
        (test_a_build_asks_what_setting_its_sound_up_cost). The reciprocals are 4096 /
        voices rounded up, never under the quotient. In the unit: the render call alone is timed (render_last), read
        and cleared at the start of the extra's block, its voices counted from the active bytes at the swap back, the
        note loop asks room_of, and the extra's line in the log shows the last room."""
        done = harness_run()
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        found = re.search(r"room of a note on: dsynth six voices 132000 -> (\d+), phase one voice 60000 -> 60000, two "
                          r"87500 -> 43750, one at 200000 -> 60000, six at 30000 -> 8000, idle -> 60000; over the quotient "
                          r"at most (\d+)", done.stdout)
        self.assertIsNotNone(found, done.stdout)
        self.assertTrue(22000 <= int(found.group(1)) <= 22033, found.group(1))
        self.assertLessEqual(int(found.group(2)), 245)
        unit = load("module", "build_b59_extra.cpp")
        table = re.search(r"ROOM_RECIPROCAL\[ROOM_VOICES \+ 1\] = \{([^}]*)\};", unit).group(1)
        self.assertEqual([int(v) for v in table.split(",")], [0] + [-(-4096 // v) for v in range(1, 9)])
        run = between(unit, "static u32 run_extra(u32 i, u32 live, u32 locked, u32 r0, u32 r1, u32 r2) {", "\n}\n")
        self.assertLess(run.index("u32 render_before = x->render_last;"), run.index("x->render_last = 0;"))
        self.assertIn("room = room_of(x, render_before, build);", run)
        timed = run.index("u32 tr = cycles_now();")
        self.assertLess(timed, run.index("RENDER(r0, r1, r2);"))
        self.assertLess(run.index("DRUM_RENDER(r0, r1, r2);"), run.index("x->render_last = cycles_now() - tr;"))
        self.assertLess(run.index("x->render_last = cycles_now() - tr;"), run.index("swap_out(i, kind, slot);"))
        swap_out = between(unit, "static void swap_out(u32 xi, u32 kind, u32 slot) {", "\n}\n")
        self.assertIn("x->voices = bytes_set(a0) + bytes_set(a1);", swap_out)
        self.assertRegex(unit, r'"extra sounds: extra %u: [^"]*, last room %u"')
        self.assertNotRegex(between(unit, "static u32 room_for(", "\n}\n"), r"[^/]/[^/*]")   # no division

    def test_a_build_asks_what_setting_its_sound_up_cost(self):
        """A build (an extra set up for its sound: factory, layers, swap and render in one block) runs only for a note on
        the guard takes, one a block, in the same run through the gate and the note loop itself (may_build,
        build_takes, take_notes with stand-ins): under a load of 350,000 a build's 186,000 does not fit, nothing is
        built, its note on is refused and told to its pack (WHY_BUDGET) and its note off dropped; a note taken back and
        a note off waiting build nothing and tell nothing, and ahead of a note on they leave the note on to decide; a
        sound never built asks 186,000 for its first note and 60,000 for the next; a second build in the block waits,
        its note on and off kept and not refused, and plays in the next block, on then off; a synth sound whose last
        build took 150,000 asks 150,000, a drum sound's 90,000 is asked too; after an engine change on the slot (or
        another effect, LFO, ride or dry word) the kept cost is not asked: 186,000; 400,000 is held at half the budget
        (250,000); a note on an extra that sounds keeps its voice's share. In the unit: build_cost by sound with what
        the build set up, written word by word from the block that built it and left alone by the emptying; build_now
        cleared at each busy block and taken only once the line pool lets the build go on; the build decided before
        anything is built."""
        done = harness_run()
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        found = re.search(r"a build: refused under a load of 350000 -> 0 built, told why 9; unknown cost -> 246000 for two "
                          r"notes, a second build in the block -> 0 \(waits\), the next block -> built; known 150000 -> "
                          r"270000 for three notes, a drum's 90000 -> 90000, another engine -> 186000; 400000 -> 250000; a "
                          r"sounding extra's note -> (\d+)", done.stdout)
        self.assertIsNotNone(found, done.stdout)
        self.assertTrue(22000 <= int(found.group(1)) <= 22033, found.group(1))
        self.assertEqual(why_numbers(load("module", "build_r6e_card.h"))["OP1F_EXTRA_WHY_LOAD"], 9)
        n = limits()
        self.assertEqual(n["OP1F_EXTRA_BUILD_ROOM"], 186000)
        self.assertTrue(n["OP1F_EXTRA_ROOM"] <= n["OP1F_EXTRA_BUILD_ROOM"] <= n["OP1F_EXTRA_BUDGET"] >> 1)
        self.assertIn("80,000, 180,000 and 199,000", load("module", "build_b59_extra_limits.h"))
        unit = load("module", "build_b59_extra.cpp")
        self.assertIn("struct BuildKey { u32 type, ride, fx_word, lfo_word, dry; };", unit)
        self.assertIn("static struct BuildCost { u32 cost; BuildKey key; } build_cost[16];", unit)
        run = between(unit, "static u32 run_extra(u32 i, u32 live, u32 locked, u32 r0, u32 r1, u32 r2) {", "\n}\n")
        self.assertIn("BuildKey key = { type, ride, fx_word, lfo_word, dry };", run)
        self.assertIn("(x->type != type || x->ride != ride || x->fx_word != fx_word || x->lfo_word != lfo_word || "
                      "x->dry != dry)", run)                # the five words a build sets up, the key's five
        gate = run.index("if (!may_build(x, sound, key)) return 0;")
        self.assertLess(run.index("if (waiting(x) == 0) return 0;"), gate)
        self.assertLess(gate, run.index("build = 1;"))
        taken = run.index("if (build) build_now = 1;")
        self.assertLess(run.index("lines[clean].state = LINE_USED;"), taken)   # after the line pool lets it go on
        self.assertLess(run.index("if (stale) return 0;"), taken)
        self.assertLess(taken, run.index("swap_in(i, kind, slot);"))
        self.assertLess(gate, run.index("FACTORY(type, SIX_WORDS, slot);"))
        self.assertEqual(run.count("build = 1;"), 1)
        self.assertEqual(unit.count("build_now = 1;"), 1)
        self.assertIn("u32 room = room_of(x, render_before, build);\n        take_notes(x, sound, kind, slot, room, build);", run)
        self.assertNotIn("NOTE_ON(", run)                   # the note ons are take_notes' alone
        self.assertLess(run.index("    x->cost_last = cost;\n"), run.index("    if (build) {                    "))
        kept = between(run, "BuildCost* c = &build_cost[sound];", "    }\n")
        for word in ("cost", "key.type", "key.ride", "key.fx_word", "key.lfo_word", "key.dry"):
            self.assertIn("c->%s = %s;" % (word, word), kept)
        self.assertIn("room_taken = 0;\n    build_now = 0;", between(unit, "static void guard_block() {", "\n}\n"))
        may = between(unit, "static u32 may_build(", "\n}\n")
        self.assertLess(may.index("if (build_now != 0) return 0;"), may.index("build_takes(x, sound, build_room(sound, key))"))
        self.assertNotIn("build_now = 1;", may)
        room = between(unit, "static u32 build_room(", "\n}\n")
        self.assertIn("c->key.type == key.type && c->key.ride == key.ride && c->key.fx_word == key.fx_word &&", room)
        self.assertIn("c->key.lfo_word == key.lfo_word && c->key.dry == key.dry", room)
        loop = between(unit, "static void take_notes(", "\n}\n")
        self.assertRegex(loop, r"room_taken = need;\n\s*room = room_next\(room, first\);[^\n]*\n\s*first = 0;")
        self.assertIn("BuildKey key = { x->type, x->ride, x->fx_word, x->lfo_word, x->dry };\n        return build_room(x->sound, key);",
                      between(unit, "static u32 room_of(", "\n}\n"))
        for name in ("static void empty_extra(", "static void guard_rest("):
            self.assertNotIn("build_cost", between(unit, name, "\n}\n"), name)
        for name in ("static u32 build_room(", "static u32 build_takes(", "static u32 may_build(", "static u32 room_next(",
                     "static void take_notes("):
            self.assertNotRegex(between(unit, name, "\n}\n"), r"[^/]/[^/*]", name)   # no division
        self.assertIn("A note that has to set up its sound (a build: the factory, the layers, the swap and the render in "
                      "one\n// block) asks what setting that sound up cost the last time (build_cost), "
                      "OP1F_EXTRA_BUILD_ROOM the first time, and\n// one build runs a block at most (build_now).", unit)
        page = section()
        self.assertIn("A note that has to set up its sound on an extra asks for what setting that sound up cost the last "
                      "time (186,000 cycles the first time), and one sound is set up a block at most: another waits for "
                      "the next block, its notes kept.", page)
        self.assertIn("`room` is not 0 while one more note on an extra already set up has room under the load guard; a "
                      "note that needs its sound set up asks more (what setting it up cost) and may be refused while "
                      "`room` reads 1.", page)

    def test_a_sound_that_goes_first_ends_the_oldest_tails(self):
        """Base 66's rule, in the same run with stand-ins for the synth's voice records, the list's entries, the
        active bytes and the drum's objects, keys, key records and release steps: op1f_extra_first answers 0 before a
        join and 1 after, one sound a pack (a later call replaces it, -1 or 16 clears), first_any following the marks.
        After a synth extra's render its tails are its active voices less those its list's notes hold (a one-voice
        mode's -2 holds them all), a voice newly a tail stamped after the others; a drum sampler's are its voices in a
        one-shot or group mode, key up, not fading, rendered since their hit, whose fade is short (not mode 0, a held
        key, a dbox object, a key past 23, a hit not yet rendered, a long fade): marked, they are choked, and one
        silent gives its room (40,000) while its extra sounds on; one taken by a key or hit again is dropped. A room is
        given only for a voice its render freed, only while its extra still sounds or waits after that render (a voice
        on, a list entry, a note waiting: 30,000 each); left silent and idle, or fading out in that block, it gives none
        (0), its waiter told all the same. A synth voice the unit itself is ending (state 7 or 8) is no tail. A note on
        of the sound
        60,000 short marks the oldest tails across the other extras (what one more voice costs each learned: 20,009 and
        30,000; none from one not learned), only as many as it needs: three tails of two extras, the wait 2, no credit
        yet. It answers 2 while they end (a synth voice still falling after its render followed to the next) and in
        the block the last went silent, 1 in the next on the credit the guard moved in (80,009), kept. The guard's step
        holds the credit under the load's excess over the last block (80,000 with 20,000 fresh over 450,000 of 400,000:
        70,000). A drum extra's older tail is marked first, but none from an extra whose sound goes first, a fading one,
        one not learned or one marked for another note; all the tails there are (120,027) cover 120,027 and not 120,028
        (0, nothing marked); a sound not marked answers 0; 0 after four busy blocks with its marks cleared. The
        reviewer's chord through take_notes: two notes wait, the first is taken on the credit, kept, and the second marks
        only what the credit lacks (two tails more). A stale wait ends when its note is taken back or let in plainly. A
        build's note that does not fit waits (build_takes 0, nothing refused), then builds. A wait whose note is taken
        back and dropped by build_takes or, on a built idle extra, by drop_offs is over, the victims' marks gone; a new
        note at another place of the list after a wait whose note left is a new wait (2), while the same note ten busy
        blocks on is refused by its timeout (goes_first's place, tail_at). A victim emptied while marked and one
        quieted while its tail falls give no room, the waiter told (wait 0); keep_extra and drop_extra end the waiter's
        wait and drop its credit (throw_wait). tails_begin and tails_follow: begun 0x19 (one held and one already silent
        given up, no room), 0x8 still falling after the render, 40,000 given in all; voices the unit itself takes
        (state 6, 7, 8) are let be."""
        done = harness_run()
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("a sound that goes first: marked 1, cleared 0; tails 0x15, a newer one stamped higher 1; drum tails "
                      "0xc1, choked 0xc1, given 40000; 60000 short -> marked 0x1 and 0x9, wait 2, credit 0; answers 2 2 2 "
                      "2 1, credit 76884 kept; the guard: 80000 and 20000 fresh over a load 450000 of a block 400000 -> "
                      "70000; a drum's older tail -> 0x2; none from 4 of 4; all tails 120027 -> 2, 120028 -> 0; after 4 "
                      "blocks 0; the chord: 2 notes wait, 1 taken, credit 50009 kept, the next marks 0x2 and 0x8; taken "
                      "back -> wait 0, let in -> wait 0; a build waits -> 0, then 1; a note gone outside take_notes -> wait "
                      "over 1 (build), 1 (idle); a new note at another place -> 2, the same note ten blocks on -> 0; a "
                      "victim emptied and one quieted -> 0 fresh, wait 0; begun 0x19, falling 0x8, then 40000 given; the "
                      "unit's own 6, 7, 8 -> begun 0x0; a freed tail's room: its extra left silent 0, a voice on 30000, a "
                      "list entry 30000, a note waiting 30000, fading out with a voice on 0; the unit's own 7 and 8 left out "
                      "of tails -> 0x5", done.stdout)
        unit = load("module", "build_b59_extra.cpp")
        run = between(unit, "static u32 run_extra(u32 i, u32 live, u32 locked, u32 r0, u32 r1, u32 r2) {", "\n}\n")
        began = run.index("if (x->end_mask != 0) tails_begin(x, kind, slot);")
        self.assertLess(run.index("take_notes(x, sound, kind, slot, room, build);"), began)
        self.assertLess(began, run.index("RENDER(r0, r1, r2);"))
        followed = run.index("if (x->falling != 0) tails_follow(x, kind);")
        self.assertLess(run.index("DRUM_RENDER(r0, r1, r2);"), followed)
        self.assertLess(followed, run.index("if (first_any != 0) tails_after(x, kind, slot);"))
        self.assertLess(run.index("if (first_any != 0) tails_after(x, kind, slot);"), run.index("swap_out(i, kind, slot);"))
        guard = between(unit, "static void guard_block() {", "\n}\n")
        self.assertIn("busy_blocks = busy_blocks + 1u;\n    if (busy_blocks == 0) busy_blocks = 1;", guard)
        self.assertLess(guard.index("load = took > fall ? took : fall;"), guard.index("u32 excess = load - took;"))
        self.assertLess(guard.index("if (x->tail_credit > excess) x->tail_credit = excess;"),
                        guard.index("x->tail_credit += x->tail_fresh;"))
        for name in ("static void empty_extra(", "static void quiet_extra("):
            self.assertIn("tails_drop(i);", between(unit, name, "\n}\n"), name)
        self.assertIn("wait_drop((u32)(x - extras));", between(unit, "static void throw_wait(", "\n}\n"))
        for name in ("static void drop_extra(", "static void keep_extra("):
            body = between(unit, name, "\n}\n")
            self.assertIn("throw_wait(x, why);", body, name)
            self.assertNotIn("wait_drop(", body, name)        # throw_wait drops the wait
        self.assertRegex(unit, r"empty_extra\(found\);[^\n]*\n\s*wait_drop\(found\);")   # an idle extra given a new sound
        self.assertEqual(len(re.findall(r"\bwait_drop\(", unit)), 4)   # declared, defined, and those two calls
        self.assertIn("A sound that goes first", section())

    def test_the_base_exports_the_part_and_nothing_inner(self):
        """base.json exports the part's nine names and base 66's op1f_extra_first, and no other op1f_extra name, lists
        the unit's two sources, and keeps the base's inner words to itself."""
        recipe = load("packs", "base.json")
        exports = recipe["exports"]
        self.assertEqual(sorted(e for e in exports if e.startswith("op1f_extra")), sorted(ALL))
        for name in ALL:
            self.assertEqual(exports.count(name), 1, name)
        for name in INNER:
            self.assertNotIn(name, exports)
        self.assertEqual([e for e in exports if e.startswith("op1f_engines_twice")], [])
        for source in ("module/build_b59_extra.cpp", "module/build_b59_extra.s"):
            self.assertIn(source, recipe["sources"])

    def test_the_header_and_the_pages_name_every_export(self):
        """Each exported name is declared in its own block under its own name, base 59's nine in base 59's block and
        op1f_extra_first in "Base 66: a sound that goes first" (to the next part's); neither block declares a name the
        base does not export; docs/base.md's section names each, and docs/packs.md names the mark."""
        for text, names in ((block(), NAMES), (first_block(), FIRST)):
            for name in names:
                self.assertIn('OP1F_NAMED("%s")' % name, text, name)
            self.assertEqual(sorted(set(re.findall(r'OP1F_NAMED\("(\w+)"\)', text))), sorted(names))
        self.assertIn('extern "C" const char op1f_extra_1 OP1F_NAMED("op1f_extra_1");', block())   # strong: a pack adds the weak
        self.assertIn('extern "C" int op1f_extra_first(const Op1fCard* card, int sound) OP1F_NAMED("op1f_extra_first");',
                      first_block())
        page = section()
        for name in ALL:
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
        """Four extras (the header, the page, the state record's `most`, duet's page), no page left saying two; the
        room's floor under its most under the budget under the cut under the block; 8 packs may join; the longest echo
        tail the pages give is what the longest ring makes."""
        n = limits()
        self.assertEqual(n["OP1F_EXTRAS"], 4)
        text, page = block(), section()
        self.assertIn("up to four such", text)
        self.assertIn("up to four at once", page)
        self.assertIn("Four extras at once. A note on for a fifth sound", text)
        self.assertIn("Four extras at once. A note on for a fifth sound", page)
        self.assertIn("how many extras sound at once (%d)" % n["OP1F_EXTRAS"], text)
        self.assertIn("`most` is how many extras sound at once, %d" % n["OP1F_EXTRAS"], page)
        self.assertIn("Four extras at once, and duet uses two of them", load("examples", "duet", "README.md"))
        whole = load("docs", "base.md")
        for said in (text, whole, load("examples", "duet", "README.md")):
            self.assertNotRegex(said, r"(?i)\b(two|both) extras\b|up to two\b|the other extra\b|a third sound")
        self.assertLess(n["OP1F_EXTRA_ROOM_LEAST"], n["OP1F_EXTRA_ROOM"])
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
        self.assertEqual(sorted(used - set(ALL)), [])
        for name in used:
            self.assertRegex(duet, r'(?m)^extern "C" [^\n]*OP1F_NAMED\("%s"\) __attribute__\(\(weak\)\);$' % name)
        readme = load("examples", "duet", "README.md")
        self.assertEqual(sorted(set(re.findall(r"\bop1f_extra_\w+", readme)) - set(ALL)), [])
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
