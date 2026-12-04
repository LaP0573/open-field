"""Base 55: sound files, the load side, on the PC (module/build_b55_sounds.cpp): the queue of op1f_sound_load (sixteen
held, 0 when full or while the disk mode is open, below 0 for a bad name, slot, kind, folder or a missing file), its
posts on the key thread, the order of the applies (the instrument not active first, the active one's playing slot
last; a slot the firmware's consumer applied that pass skipped), the voices put to rest as the list's pick does, the
recording's path of a job the base posted and stock's left for every other, and the guard of the knob words' read.
tools/tests/host/sound_files_test.cpp is built once for a 32-bit target and run once, every case inside, each a named
check this test holds. Built with emscripten and node where both are at hand, else with Visual Studio's compiler for
x86 (found by vswhere, or OP1F_VCVARSALL); skipped where neither is."""
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "sound_files_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")

CHECKS = [
    # the queue
    "queue: a request answers 1 and wakes the key loop",
    "queue: nothing posted before the key turn",
    "queue: sixteen held, the seventeenth answers 0",
    "queue: the sixteen posted at the key turn, each text freed once",
    "queue: room again once posted",
    "queue: a bad name refused below 0, thirty-four characters taken",
    "queue: a bad slot refused below 0",
    "queue: a bad kind refused below 0",
    "queue: a missing file refused below 0",
    "queue: a folder not the card's refused below 0",
    "queue: the disk mode open answers 0, nothing queued",
    "queue: none posted while the disk mode is open",
    "queue: posted oldest first, each to its kind's poster with the folder's path",
    "voices: put to rest after a synth post onto the slot the voices play, after no other post",
    "queue: nothing posted twice",
    # the applies
    "apply: a job of ours lists its slot, the firmware's flag set as before",
    "apply: a job not of ours lists nothing, the firmware's flag set as before",
    "apply: each listed slot applied in the firmware's bracket",
    "apply: nothing applied again at the next turn",
    "apply: the instrument not active first, the active one's playing slot last",
    "apply: the screen asked only when the active instrument's shown slot is applied",
    "apply: with the drum active, the synth first and the drum's playing slot last",
    "apply: the screen asked once, after the applies, when the shown slot was applied",
    "apply: a slot the firmware's consumer applied this pass is skipped",
    "apply: the screen left to the firmware when its consumer applied the shown slot",
    "apply: a slot whose flag the consumer lost applied by the base, the screen asked",
    "apply: a slot flagged twice before the turn applied once",
    "apply: its line said",
    # the recording's path
    "recording: a job of ours loads <name>.raw beside its file",
    "recording: the drum job's too",
    "recording: a path held inline read as one",
    "recording: stock's path for a job not of ours",
    "recording: stock's path for a drum job not of ours",
    "recording: stock's path for a job of ours not ending in .json",
    "recording: stock's path with no job",
    # the guard of the knob words' read
    "guard: the read fills as before when the page up is the slot's engine's",
    "guard: the map asked once for each type with a page, never for one without",
    "guard: the vector handed back as it stands while the page up is another engine's",
    "guard: the map not asked again",
    "guard: the read fills again once the page up is the slot's engine's",
    "guard: the read fills as before under a screen that is no engine's page",
    "guard: the read fills as before under screen 0",
    "guard: the read fills as before for a type with no page or unknown",
    "guard: the read fills as before for a slot past the eighth",
    "guard: the read fills as before until it has made its vector",
    "guard: the draws it kept said once on the key thread's log",
    # the line
    "line: the widest under 260 with the logger's prefix",
    "line: no more than forty-eight lines said a start",
]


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


def build_and_run(out, harness=HARNESS, module=MODULE):
    """The harness built and run once: its output, or None when no compiler is at hand."""
    if shutil.which("em++") and shutil.which("node"):
        js = os.path.join(out, "sound_files.js")
        subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST", "-I", module, "-I", HOST, harness, "-o", js], check=True, capture_output=True)
        return subprocess.run(["node", js], capture_output=True, text=True)
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    with open(script, "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\ncl /nologo /std:c++17 /EHsc /W3 /Od /DOP1F_HOST /I "%s" /I "%s" /Fe:sound_files.exe "%s" || exit /b 1\n'
                % (found, module, HOST, harness))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return subprocess.run([os.path.join(out, "sound_files.exe")], capture_output=True, text=True, errors="replace")


class SoundFilesTheLoadSide(unittest.TestCase):
    done = None

    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as out:
            cls.done = build_and_run(out)

    def setUp(self):
        if self.done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")

    def test_every_named_check_of_the_queue_the_applies_the_recording_and_the_guard_holds(self):
        text = self.done.stdout + self.done.stderr
        found = {name: status for status, name in re.findall(r"^check (ok|FAIL): (.+?)\r?$", self.done.stdout, re.M)}
        self.assertEqual(sorted(found), sorted(CHECKS), "the harness's checks are the ones this test holds")
        self.assertEqual([name for name in CHECKS if found[name] != "ok"], [], text)
        self.assertEqual(self.done.returncode, 0, text)
        self.assertIn("sound files host test: ok", self.done.stdout)


if __name__ == "__main__":
    unittest.main()
