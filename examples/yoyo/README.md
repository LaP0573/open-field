# Example pack: yoyo

The level 2 example for the base: a custom page with key and knob input. It does not patch the firmware or reference any firmware addresses. [The base](../../docs/base.md), "Level 2: a page with keys and knobs", describes what level 2 provides.

**To see it**: with `yoyo.pack` and `base.pack` in `packs`, hold **shift** and press the **metronome** key in any mode. Its page opens, showing a grey string hanging from a short bar with a blue yoyo on it.

| On its page | Action |
| --- | --- |
| Turn the blue knob | Moves the yoyo up or down, 4 pixels per step, up to 56 pixels either way |
| Press the blue knob | Returns the yoyo to the center |
| Shift + metronome key | Closes the page |
| Any mode key | Closes the page and returns to that mode's screen |

All other keys and knobs pass through to the firmware as usual and affect the screen behind the page. The metronome key alone keeps its built-in behavior; with `yoyo.pack` installed, shift + metronome is handled by the pack.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, picture, and card: level 2, frame callback `yoyo_frame`, pictures, and input callback `yoyo_input` |
| `yoyo.cpp` | Input callback (handles page keys and the blue knob while the page is open) and frame callback (builds the page document once and animates the yoyo at up to 240 pixels per second) |
| `yoyo_card.s` | Pack card generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |
| `yoyo_pictures.s` | Picture directory generated from `recipe.json` by `tools/pack_build.py pictures` (do not edit) |
| `yoyo.svg.make` | Picture recipe for the custom page: references the header and closing tag of the built-in tempo screen around custom SVG elements |

Because the input callback may run on the audio thread, it neither logs nor blocks: it updates shared state read by the frame callback and opens or closes the page. It calls the base helpers `op1f_picture`, `op1f_node`, `op1f_move`, `op1f_ms`, `op1f_page_open`, `op1f_page_close`, and `op1f_log`, and requires the `op1f_level_2` capability symbol.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/yoyo/recipe.json --profile profiles/op1f-1.7.3.json --out out/yoyo.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
