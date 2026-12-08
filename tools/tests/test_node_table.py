"""The base's table of a pack picture's named parts (module/build_b64_nodes.h, base 64), which op1f_node answers from
after its first call on a document a card made: tools/tests/host/node_table_test.cpp built once for a 32-bit target
and run, every case in that one program (the table against a model of the firmware's lookup by name, before and after
a text replaced a part with parts inside it). Built with emscripten and node where both are at hand, else with Visual
Studio's compiler for x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is. Also the tree's side: the
cards unit routes op1f_node through the table, the text unit looks parts up through op1f_node and tells the table
what the label maker replaced, and the check stays off."""
import importlib.util
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "node_table_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")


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
    if shutil.which("em++") and shutil.which("node"):
        js = os.path.join(out, "node_table_test.js")
        subprocess.run(["em++", "-std=c++17", "-O1", "-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /O1 /I "%s" /Fe:node_table_test.exe "%s" || exit /b 1\n'
                % (found, MODULE, HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "node_table_test.exe")], capture_output=True, text=True, errors="replace")


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


class NodeTable(unittest.TestCase):
    def test_the_table_answers_as_the_lookup_on_the_pc(self):
        with tempfile.TemporaryDirectory() as out:
            done = build_and_run(out)
        if done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("node table host test: ok", done.stdout)

    def test_the_base_uses_it(self):
        cards = read("module", "build_r6d_cards.cpp")
        self.assertIn('#include "build_b64_nodes.h"', cards)
        node = cards[cards.index('extern "C" void* op1f_node(void* document, const char* name) {'):]
        node = node[:node.index("\n}\n")]
        # From a frame function only (never an input function on another thread), and a name the table does not hold is
        # the firmware's lookup's, as before; a part it finds there has the table made again.
        self.assertIn("if (name[0] != 0 && op1f_cards_calling() != 0 && nodes_answer(document, name, &node, &missed)) return node;", node)
        self.assertIn("node = holder != 0 ? STOCK_FIND_NODE(holder, name, 1) : find_held(document, name);", node)
        self.assertIn("if (node != 0) missed->stale = 1;", node)
        answer = cards[cards.index("static OP1F_APART int nodes_answer("):]
        answer = answer[:answer.index("\n}\n")]
        self.assertIn("if (op1f_cards_document(document) < 0) return 0;", answer)
        self.assertIn("if (found != OP1F_NODES_FOUND) {", answer)
        self.assertRegex(cards, r"#ifndef OP1F_NODES_CHECK\n#define OP1F_NODES_CHECK 0\n#endif")
        # The heap's allocator never answers 0: its room is read first, and a table that would leave less is not made.
        make = cards[cards.index("static OP1F_APART Op1fNodeTable* nodes_make("):]
        make = make[:make.index("\n}\n")]
        self.assertLess(make.index("op1f_heap_room(&largest)"), make.index("STOCK_HEAP_ALLOC(bytes)"))
        self.assertIn("NODES_HEAP_KEPT = 1 << 20", cards)
        self.assertNotIn("memory == 0", make)
        self.assertIn('extern "C" unsigned op1f_heap_room(unsigned* largest) OP1F_NAMED("op1f_heap_room");', read("module", "build_r31_heap.cpp"))
        text = read("module", "build_r6d_text.cpp")
        made = text[text.index("static Text* made("):]
        made = made[:made.index("\n}\n")]
        self.assertIn("void* node = part_of(document, part);", made)
        self.assertNotIn("STOCK_FIND_NODE", made)
        self.assertLess(made.index("STOCK_LABEL_FROM_NODE(held, node"), made.index("op1f_cards_nodes_forget(document, node);"))
        self.assertIn("return op1f_node(document, part);", text)
        header = read("module", "build_b64_nodes.h")
        for name, value in (("OP1F_NODE_ID", "0x2c"), ("OP1F_NODE_ID_LENGTH", "0x3c"), ("OP1F_NODE_ID_ROOM", "0x40"),
                            ("OP1F_NODE_ID_INSIDE", "16"), ("OP1F_NODE_CHILDREN", "0x48"), ("OP1F_NODE_CHILDREN_END", "0x4c")):
            self.assertRegex(header, r"\b%s = %s\b" % (re.escape(name), value))
        self.assertIn("`op1f_node` is fast after its first call on that document", read("docs", "base.md"))

    def test_the_build_refuses_a_pack_that_wants_a_library_name(self):
        """A first form of base 64 wanted _memset (an array set with an initialiser): the loader offers nobody that name
        and left the base out, and every pack after it. The build refuses such a pack (tools/build_all.py)."""
        spec = importlib.util.spec_from_file_location("node_table_build_all", os.path.join(ROOT, "tools", "build_all.py"))
        build_all = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(build_all)
        for name in ("_memset", "_memcpy", "_memmove", "_strlen", "_abort", "___udivsi3", "___divsi3", "___umodsi3"):
            self.assertTrue(build_all.LIBRARY_NAME.match(name), name)
        for name in ("op1f_loader_1", "op1f_loader_2", "op1f_node", "op1f_heap_room"):
            self.assertFalse(build_all.LIBRARY_NAME.match(name), name)
        with open(os.path.join(ROOT, "builder", "base.pack"), "rb") as f:
            self.assertEqual(build_all.library_wants(f.read()), [])                 # the released base, which the loader takes
        built = read("tools", "build_all.py")
        self.assertLess(built.index("wanting = [(path, library_wants(read(path))) for path in built]"), built.index("def is_kept(name):"))


if __name__ == "__main__":
    unittest.main()
