# Example pack: fold

An example of levels 9 and 10 of the base: a custom stereo (2-channel) wavefolder synth engine added to the built-in synth engine list. It does not patch the firmware or reference any firmware addresses. [Level 9](../../docs/level-9.md) describes the synth engine API, [level 10](../../docs/level-10.md) describes displaying live post-modulation parameter values, and both use this pack as an example.

**To hear it**: with `fold.pack` and `base.pack` in `packs`, hold **shift** and press **T1** on a synth patch, then select `fold` (the list is alphabetical, so it appears right after `fm`). Playing produces a hollow, buzzy tone—brighter with higher velocity and higher `fold`, with stereo variation between left and right. The built-in envelope, play mode, glide, effects, and LFOs all work on it normally.

| On its page (T1) | Action |
| --- | --- |
| Turn the blue knob | `fold`: wavefolding amount, 0 to 100 (default 40) |
| Turn the second knob | `symmetry`: offsets left and right folding apart, -50 to 50 (default 0) |
| Turn the third knob | `sub`: sine oscillator one octave down, 0 to 100 (default 20) |
| Turn the red knob | `drive`: drives the summed signal into a soft limiter, 0 to 100 (default 30) |

The UI uses the base's blank page and paints the four live parameter values in the knob colors.

**Memory.** None. Each voice's two oscillator phases are stored in static pack data, which is safe because the base renders voices sequentially one at a time.

**Presets.** Ships with two presets, `hollow` and `buzz`. The base writes them into a `fold` folder in the unit's preset list the first time the pack runs; the folder appears after the next reboot. Presets are only installed if the unit has space for both plus 20 spare user slots (the unit holds at most 500 user presets).

**Without the pack.** Patches saved with `fold` are stored as built-in `dsynth` patches. With open-field and without `fold.pack`, they play silently and T1 shows `'fold' is not on this unit`. On stock firmware, they play `dsynth`. Reinstalling `fold.pack` restores `fold`.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, and card: level 10, frame callback `fold_frame`, no input callback, no folder, and one `ask` registering a stereo (2-channel) synth engine named `fold`, declaring 25,000 cycles per voice and no working memory, with four parameters, two presets, and its `shown` callback |
| `fold.cpp` | Engine DSP `fold_render` (renders one voice's block, left then right, on the audio thread), `fold_shown`, and the frame callback (paints the page) |
| `fold_card.s` | Pack card, `ask`, and embedded presets generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |
| `hollow.json`, `buzz.json` | The two presets in the unit's native synth preset format, read from the recipe directory by `tools/pack_build.py` |

It calls the base helpers `op1f_page_stand_in`, `op1f_param_heard`, `op1f_paint_box`, `op1f_paint_text`, and `op1f_log`, and requires the `op1f_level_10` capability symbol.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/fold/recipe.json --profile profiles/op1f-1.7.3.json --out out/fold.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
