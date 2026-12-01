# Example pack: pluck

An example of levels 9 and 10 of the base: a custom plucked-string synth engine added to the built-in synth engine list. It does not patch the firmware or reference any firmware addresses. [Level 9](../../docs/level-9.md) describes the synth engine API, [level 10](../../docs/level-10.md) describes displaying live post-modulation parameter values, and both use this pack as an example.

**To hear it**: with `pluck.pack` and `base.pack` in `packs`, hold **shift** and press **T1** on a synth patch, then select `pluck` (the list is alphabetical, so it appears right after `phase`). Every key plays a plucked string—louder and brighter when played harder, duller when played softly. The built-in envelope, play mode, glide, effects, and LFOs all work on it normally.

| On its page (T1) | Action |
| --- | --- |
| Turn the blue knob | `tone`: pluck brightness (default 60) |
| Turn the second knob | `decay`: how long the string rings (default 70) |
| Turn the third knob | `damping`: how quickly the tone darkens as it rings (default 40) |
| Turn the red knob | `pick`: pluck position, from the middle of the string toward its end (default 25) |
| Shift + blue knob | `body`: subtle warmth (default 30) |
| Shift + second knob | `drift`: slow pitch drift (default 10) |
| Shift + third knob | `noise`: breath noise that keeps the string vibrating (default 0) |
| Shift + red knob | `level`: output level (default 80) |

Every parameter ranges from 0 to 100. The UI uses the base's blank page and paints the eight live parameter values in two rows using the knob colors. Routing an LFO to `drift` and holding a key shows the value moving in real time.

**Presets.** Ships with two presets, `nylon` and `harp`. The base writes them into a `pluck` folder in the unit's preset list the first time the pack runs; the folder appears after the next reboot. Presets are only installed if the unit has space for both plus 20 spare user slots (the unit holds at most 500 user presets). If you delete the folder, the presets are only reinstalled when the pack's version increases.

**Without the pack.** Patches saved with `pluck` are stored as built-in `dsynth` patches. With open-field and without `pluck.pack`, they play silently and T1 shows `'pluck' is not on this unit`. On stock firmware, they play `dsynth`. Reinstalling `pluck.pack` restores `pluck`.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, and card: level 10, frame callback `pluck_frame`, no input callback, no folder, and one `ask` registering a mono (1-channel) synth engine named `pluck`, declaring 33,000 cycles per voice and 16 KiB of memory per voice, with eight parameters, two presets, and its `reset` and `shown` callbacks |
| `pluck.cpp` | Engine DSP `pluck_render` (renders one voice's audio block on the audio thread), `pluck_reset` (clears a voice's string buffer on the display thread), `pluck_shown`, and the frame callback (paints the page) |
| `pluck_card.s` | Pack card, `ask`, and embedded presets generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |
| `nylon.json`, `harp.json` | The two presets in the unit's native synth preset format, read from the recipe directory by `tools/pack_build.py` |

It calls the base helpers `op1f_page_stand_in`, `op1f_param_heard`, `op1f_paint_box`, `op1f_paint_text`, and `op1f_log`, and requires the `op1f_level_10` capability symbol.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/pluck/recipe.json --profile profiles/op1f-1.7.3.json --out out/pluck.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
