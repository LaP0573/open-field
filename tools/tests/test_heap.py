"""The OS heap's real free memory and its top-up from the base's reserve (module/build_r31_heap.cpp) on the PC.

tools/tests/host/heap_test.cpp is built once with Visual Studio's compiler for a 32-bit target (found by vswhere, or
OP1F_VCVARSALL), in a temporary folder, beside dlmalloc 2.8.6 (tools/tests/host/dlmalloc-2.8.6.c, public domain:
MSPACES, ONLY_MSPACES, FOOTERS 0, USE_LOCKS 0, no morecore, DEBUG 1 so that its own checks run and end the run when
they fail; its mmap and growth shut at run time) and the paint unit (module/build_r6b_paint.cpp), and run once. The
program fills the heap and sees a top-up (least_addr lowered, the line, the notice for 5 s by the clock and the held
page drawn whole after it), runs thousands of random mallocs, memaligns and frees across several top-ups with
dlmalloc's checks and every block's bytes held, a request larger than a step, the ceiling and then nothing; holds the
walk's numbers to a count of its own (and to mspace_mallinfo before any top-up); cuts a walk short by a corrupt
pointer, a looping ring and a wrong size; and holds the widest lines, the logger's prefix of 36 included, under 260.
It must exit 0 and print "heap host test: ok". Skipped where Visual Studio's compiler is not installed.

Also, without a compiler: the unit's plain-code rules, the two places in both profiles and the base's table, and the
spare memory's total in the memory unit, the card header and the pack tool.
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
UNIT = os.path.join(MODULE, "build_r31_heap.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")

DL_CONFIG = """/* tools/tests/test_heap.py: dlmalloc 2.8.6 as the firmware has it, its checks on. */
#define MSPACES 1
#define ONLY_MSPACES 1
#define FOOTERS 0
#define USE_LOCKS 0
#define HAVE_MORECORE 0
#define DEBUG 1
#define ABORT_ON_ASSERT_FAILURE 1
void heap_dlmalloc_abort(int line);
#define ABORT heap_dlmalloc_abort(__LINE__)
"""

# The paint unit's stand-in header for the PC (module/build_r6b_paint.cpp takes it in under OP1F_HOST): a count of the
# pixels stored, which the harness defines.
MOCK_PAINT = """#ifndef OP1F_MOCK_PAINT_R1_H
#define OP1F_MOCK_PAINT_R1_H
extern unsigned int mock_stores;
#define PUT(at, value) (++mock_stores, *(at) = (value))
#endif
"""

PLACES = {"0x8d4e42ce": ("op1f_heap_malloc_call", "0x83e86e30"), "0x8d4e4352": ("op1f_heap_memalign_call", "0xc17ff94c")}


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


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


class OnThePC(unittest.TestCase):
    def test_top_up_walk_ceiling_and_lines(self):
        found = vcvarsall()
        if found is None:
            self.skipTest("needs Visual Studio's compiler (vcvarsall.bat)")
        with tempfile.TemporaryDirectory() as out:
            with open(os.path.join(out, "dl_config.h"), "w", encoding="ascii", newline="\r\n") as f:
                f.write(DL_CONFIG)
            with open(os.path.join(out, "mock_paint_r1.h"), "w", encoding="ascii", newline="\r\n") as f:
                f.write(MOCK_PAINT)
            script = os.path.join(out, "build.bat")
            with open(script, "w", encoding="ascii", newline="\r\n") as f:
                f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\n'
                        'cl /nologo /c /w /O2 /FI"%s" /Fo:dlmalloc.obj "%s" || exit /b 1\n'
                        'cl /nologo /c /std:c++17 /EHsc /W3 /WX /O2 /DOP1F_HOST /I "%s" /I "%s" /Fo:paint.obj "%s" || exit /b 1\n'
                        'cl /nologo /std:c++17 /EHsc /W3 /WX /O2 /DOP1F_HOST /I "%s" /I "%s" /Fe:heap.exe "%s" dlmalloc.obj paint.obj || exit /b 1\n'
                        % (found, os.path.join(out, "dl_config.h"), os.path.join(HOST, "dlmalloc-2.8.6.c"),
                           MODULE, out, os.path.join(MODULE, "build_r6b_paint.cpp"),
                           MODULE, HOST, os.path.join(HOST, "heap_test.cpp")))
            built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
            self.assertEqual(built.returncode, 0, "the heap test does not build:\n" + built.stdout[-4000:] + built.stderr)
            done = subprocess.run([os.path.join(out, "heap.exe")], capture_output=True, text=True, errors="replace", cwd=out, timeout=120)
        self.assertEqual(done.returncode, 0, done.stdout[-4000:] + done.stderr)
        self.assertIn("heap host test: ok", done.stdout)


class TheUnit(unittest.TestCase):
    def test_plain_code(self):
        """No division, no remainder, nothing that needs a runtime."""
        code = re.sub(r"//[^\n]*", "", read("module", "build_r31_heap.cpp"))
        code = re.sub(r'"[^"\n]*"', '""', code)
        self.assertNotIn("/", code)
        self.assertNotIn("%", code)

    def test_the_reserve_is_written_as_block_numbers(self):
        text = read("module", "build_r31_heap.cpp")
        self.assertIn("static const u32 RESERVE_FROM = 0x8a00u << 16;", text)
        self.assertIsNone(re.search(r"0x8[abc]0{6}", text), "the reserve written as a block number, in the comments too")

    def test_the_names_the_places_call_and_the_names_others_call(self):
        text = read("module", "build_r31_heap.cpp")
        self.assertIn('extern "C" void* op1f_heap_malloc_call(void* state, unsigned bytes) OP1F_NAMED("op1f_heap_malloc_call");', text)
        self.assertIn('extern "C" void* op1f_heap_memalign_call(void* state, unsigned alignment, unsigned bytes) '
                      'OP1F_NAMED("op1f_heap_memalign_call");', text)
        self.assertIn('extern "C" void op1f_heap_line() OP1F_NAMED("op1f_heap_line");', text)
        self.assertIn('extern "C" void op1f_heap_frame(u16* fb) OP1F_NAMED("op1f_heap_frame");', text)
        self.assertIn('op1f_cards_redraw_whole() OP1F_NAMED("op1f_cards_redraw_whole") __attribute__((weak));', text)
        measure = read("module", "build_r2_measure.cpp")
        self.assertIn('extern "C" void __attribute__((weak)) op1f_heap_line() asm("op1f_heap_line");', measure)
        self.assertIn('extern "C" void __attribute__((weak)) op1f_heap_frame(u16* fb) asm("op1f_heap_frame");', measure)
        self.assertIn("module/build_r31_heap.cpp", json.loads(read("packs", "base.json"))["sources"])

    def test_the_firmware_s_addresses_are_the_1_7_3_ones(self):
        code = re.sub(r"//[^\n]*", "", read("module", "build_r31_heap.cpp"))
        named = sorted(set(re.findall(r"0x[0-9a-f]{8}u", code)))
        self.assertEqual(named, sorted(["0x8c058c4cu", "0x8c05968au", "0x8c05904eu", "0x8c04fdc4u", "0x8c050090u", "0x8c053a20u",
                                        "0x080226e8u", "0x080226ecu", "0x080226f0u"]))


class ThePlaces(unittest.TestCase):
    def test_both_profiles_hold_the_two_calls_with_their_sums_and_no_trampoline(self):
        for name in ("op1f-1.7.3.json", "op1f-1.7.3-n2.json"):
            profile = json.loads(read("profiles", name))
            places = {place["address"]: place for place in profile["patches"]}
            table = [t for t in profile["tables"] if t["file"] == "module/build_r6d_base_table.s"][0]
            entries = {entry["address"]: entry for entry in table["entries"]}
            for address, (target, total) in PLACES.items():
                self.assertEqual((places[address]["length"], places[address]["sum"], places[address]["group"]), (8, total, "base"), name)
                self.assertEqual((entries[address]["form"], entries[address]["target"]), ("call", target), name)
                self.assertNotIn("room", entries[address])
                self.assertNotIn("copies", entries[address])
        table_text = read("module", "build_r6d_base_table.s")
        for address, (target, total) in PLACES.items():
            self.assertRegex(table_text, r"\.long 0x00000012, %s, %s, %s, 0 " % (address, target, total))


class TheSpareMemory(unittest.TestCase):
    def test_the_spare_memory_ends_below_the_reserve(self):
        memory = read("module", "build_r5_memory.cpp")
        self.assertIn("static constexpr u32 SPARE_TO[STRETCHES] = { 0x8800u << 16, 0x8a00u << 16 };", memory)
        self.assertIn("SPARE_BYTES = 66846720u;", memory)
        self.assertEqual((32 << 20) + ((0x8a00 - 0x8804) << 16), 66846720)
        self.assertIn("OP1F_MEMORY_SPARE = 66846720,", read("module", "build_r6e_card.h"))
        sys.path.insert(0, os.path.join(ROOT, "tools"))
        import pack_build
        self.assertEqual(pack_build.MEMORY_SPARE, 66846720)
        self.assertEqual(pack_build.MEMORY_ALL_MOST, 66846720 + (16 << 20))
        self.assertIn("63.75 MiB", read("docs", "level-6.md"))


if __name__ == "__main__":
    unittest.main()
