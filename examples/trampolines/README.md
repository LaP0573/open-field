# Example pack: trampolines

The smallest pack that directly patches the firmware, kept here as a template for packs that must hook stock firmware code. [A first pack](../../docs/first-pack.md), "A pack that changes the firmware", walks through it step by step. Packs that only need base APIs should follow `wink`, `yoyo`, or `list` instead, which reference no firmware addresses ([the base](../../docs/base.md)).

It adds no visible or audible feature. It hooks the entry point of two firmware functions called once each during boot, increments a counter, and writes one message to the unit's log. It has no dependencies—not even `base.pack`. It has only been tested on hardware under OS 1.7.0; the OS 1.7.3 version has been built and verified on a host computer, and has not yet been tested on hardware.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, and source files |
| `profile.json` | The two firmware patch sites: address, length, and checksum each (contains no firmware bytes) |
| `trampolines_table.s` | Patch table generated from `profile.json` by `tools/table_build.py` (do not edit) |
| `trampolines.s` | The two hook routines and their trampoline buffers |
| `trampolines.cpp` | Writes the message to the unit's log |

At every boot, the loader validates each patch site against its checksum, copies the displaced instructions into the pack's trampoline buffers, and writes the two jumps.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/trampolines/recipe.json --profile examples/trampolines/profile.json --out out/trampolines.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
