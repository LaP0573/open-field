"""Base 63, a drum engine that sounds (module/build_b63_drum_voices.cpp): tools/tests/host/drum_voices_test.cpp built once
for a 32-bit target and run, every case in that one program (emscripten and node, else Visual Studio's compiler for x86;
skipped where neither is at hand).
Also the tree's side: the mark exported, the sources listed, the header's tables, the place in both profiles and the
table, and a recipe's ask read by tools/pack_build.py as the base holds it."""
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "drum_voices_test.cpp")
PLACE = "0x8f01150c"


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


def pack_build():
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    spec = importlib.util.spec_from_file_location("pack_build", os.path.join(ROOT, "tools", "pack_build.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")


def vcvarsall():
    """Visual Studio's compiler for x86, as tools/tests/test_engines_room.py finds it (OP1F_VCVARSALL, else vswhere)."""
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
    """The harness built and run once: its output, or None when no compiler is at hand (emscripten and node first)."""
    if shutil.which("em++") and shutil.which("node"):
        js = os.path.join(out, "drum_voices_test.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /Fe:drum_voices.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "drum_voices.exe")], capture_output=True, text=True, errors="replace")


class DrumVoices(unittest.TestCase):
    def test_the_voices_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("all drum voices cases passed", done.stdout)

    def test_the_base_offers_it(self):
        recipe = load("packs", "base.json")
        self.assertIn("op1f_drum_voices_1", recipe["exports"])
        for source in ("module/build_b63_drum_voices.cpp", "module/build_b63_drum_voices.s"):
            self.assertIn(source, recipe["sources"])
        header = load("module", "build_r6e_card.h")
        self.assertIn('extern "C" const unsigned op1f_drum_voices_1 OP1F_NAMED("op1f_drum_voices_1");', header)
        self.assertIn("enum { OP1F_DRUM_ENGINE_VOICES = 2 };", header)
        self.assertIn("sizeof(Op1fDrumVoices) == 48 && sizeof(Op1fDrumVoiceBlock) == 56", header)

    def test_the_place_in_both_profiles_and_the_table(self):
        for profile in ("op1f-1.7.3.json", "op1f-1.7.3-n2.json"):
            d = load("profiles", profile)
            patches = [p for p in d["patches"] if p["address"] == PLACE]
            self.assertEqual(len(patches), 1, profile)
            self.assertEqual((patches[0]["length"], patches[0]["group"], patches[0]["sum"]), (8, "base", "0x3e968a93"), profile)
            entries = [e for t in d["tables"] if t["part"] == "base" for e in t["entries"] if e["address"] == PLACE]
            self.assertEqual(len(entries), 1, profile)
            self.assertEqual((entries[0]["form"], entries[0]["target"], entries[0]["room"], entries[0]["copies"]),
                             ("jump", "op1f_drum_factory_entry", "op1f_drum_factory_room", 8), profile)
        self.assertEqual(load("module", "build_r6d_base_table.s").count(", 0x8f01150c, op1f_drum_factory_entry, 0x3e968a93, op1f_drum_factory_room "), 1)

    def test_a_recipe_s_drum_engine_that_sounds(self):
        pb = pack_build()
        page = pb.drum_page_of_card(1, {"kind": "drum engine", "name": "chop", "shown": None}, [])
        self.assertEqual(page, (12, "chop", 0, {"shown": None}, {}))      # a page alone: base 43's ask, as it was
        self.assertEqual(pb.table_bytes_of(page), 28)
        self.assertFalse(pb.has_drum_voices([page]))
        ask = pb.drum_page_of_card(1, {"kind": "drum engine", "name": "thump", "shown": "thump_shown", "render": "thump_render",
                                       "reset": None, "cycles": 9000, "voice_bytes": 64, "voice_align": 16, "stereo": True}, [])
        self.assertEqual(ask, (12, "thump", pb.DRUM_ENGINE_VOICES | pb.ENGINE_STEREO, {"shown": "thump_shown", "render": "thump_render", "reset": None},
                               {"cycles": 9000, "voice_bytes": 64, "voice_align": 16}))
        self.assertEqual(pb.table_bytes_of(ask), 48)
        self.assertTrue(pb.has_drum_voices([ask]) and pb.has_drum_page([ask]))
        self.assertEqual(pb.ask_words(*ask), "drum engine 'thump', rides the drum sampler, sounds, 9000 cycles a voice, stereo, 64 bytes a voice on 16, shown")
        self.assertEqual(pb.DRUM_VOICES_MARK, "op1f_drum_voices_1")
        for wrong, said in (({"cycles": 9000}, "render"), ({"render": "r", "cycles": 0}, "cost"), ({"render": "r", "cycles": 40001}, "cost"),
                            ({"render": "r", "cycles": 9, "voice_align": 24}, "voice_align"), ({"render": "r", "cycles": 9, "stereo": 1}, "stereo"),
                            ({"render": "r", "cycles": 9, "voice_bytes": (1 << 20) + 1}, "memory")):
            with self.assertRaisesRegex(ValueError, said):
                pb.drum_page_of_card(1, dict({"kind": "drum engine", "name": "thump", "shown": None}, **wrong), [])


if __name__ == "__main__":
    unittest.main()
