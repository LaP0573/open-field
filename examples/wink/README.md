# Example pack: wink

The level 1 example for the base: a per-frame callback and one picture. It adds a small red dot to the tempo screen and blinks it—half a second on, half a second off. It does not patch the firmware or reference any firmware addresses. [A first pack](../../docs/first-pack.md) walks through it step by step, and [the base](../../docs/base.md) describes what level 1 provides.

**To see it**: with `wink.pack` and `base.pack` in `packs`, press the metronome key. The dot appears at the top of the tempo screen. On every other screen, the pack does nothing.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, picture, and card: level 1, frame callback `wink_frame`, and its pictures |
| `wink.cpp` | Frame callback: looks up the dot node by ID in the tempo screen's document, caches it, and shows or hides it using the base clock |
| `wink_card.s` | Pack card generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |
| `wink_pictures.s` | Picture directory generated from `recipe.json` by `tools/pack_build.py pictures` (do not edit) |
| `tempo.svg.make` | Picture recipe: takes the built-in tempo screen SVG and inserts the `wink_dot` element before its closing tag |

It calls the base helpers `op1f_screen`, `op1f_node`, `op1f_show`, and `op1f_log`, and requires the `op1f_level_1` capability symbol: without `base.pack`, the loader skips it and logs a message.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/wink/recipe.json --profile profiles/op1f-1.7.3.json --out out/wink.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
