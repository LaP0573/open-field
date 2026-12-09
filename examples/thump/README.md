# Example pack: thump

An example of base 63: a drum engine that sounds. It adds `thump` to the built-in drum engine list and plays the drum sound's voices itself, through the sound's own effect, level and mixer channel. It does not patch the firmware or reference any firmware addresses. [Drum engines](../../docs/drum-engine.md#a-drum-engine-that-sounds-base-63) describes the interface.

**To hear it**: with `thump.pack` and `base.pack` (base 63 or later) in `packs`, go to drum mode on a sound playing the drum sampler (any kit), hold **shift** and press **T1**, and select `thump`. The 24 keys play three synthesized drums, eight keys each from low to high: a kick whose pitch falls as it decays, a snare (a tone under noise), and a hat (bright noise). Harder notes play louder when velocity is on. The kit stays on the sound, unheard while `thump` rides it.

The drum sound's play mode (and its choke group), effect (T3), LFO (T4), level, the sequencers and MIDI all work on it as on the drum sampler. The drum sound's tuning moves the kick and snare's pitch. T1 shows the base's blank page with the engine's name: the pack has no page of its own.

**Without the pack.** A sound saved with `thump` keeps its kit. With open-field and without `thump.pack`, or on stock firmware, it plays that kit. Reinstalling `thump.pack` restores `thump`.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, and card: level 10, no frame or input callback, no folder, and one `ask` registering a mono drum engine named `thump` that sounds, declaring 16,000 cycles per voice and 64 bytes of memory per voice |
| `thump.cpp` | `thump_render`, which renders one voice's block on the audio thread and returns whether the voice still sounds |
| `thump_card.s` | Pack card and `ask` generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |

It calls no base helper, and requires the `op1f_level_10`, `op1f_drum_engine_1` and `op1f_drum_voices_1` capability symbols.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/thump/recipe.json --profile profiles/op1f-1.7.3.json --out out/thump.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
