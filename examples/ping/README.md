# Example pack: ping

An example of levels 8 and 10 of the base: a custom tempo-synced ping-pong stereo delay added to the built-in effect lists. It does not patch the firmware or reference any firmware addresses. [Level 8](../../docs/level-8.md) describes the effect API, [level 10](../../docs/level-10.md) describes displaying live post-modulation parameter values, and both use this pack as an example.

**To hear it**: with `ping.pack` and `base.pack` in `packs`, open the mixer master effect list as usual and select `ping` (between `phone` and `punch`). Everything you play echoes on the beat—left, right, left. It also works on individual synth or drum patches via shift + T3.

| On its page (T3) | Action |
| --- | --- |
| Turn the blue knob | `time`: tempo-synced delay time from 1 to 4 sixteenth notes (sixteenth, eighth, dotted eighth, quarter; default 3) |
| Turn the second knob | `feedback`: feedback amount from 0 to 90 percent (default 40) |
| Turn the third knob | `spread`: stereo bounce width from 0 (centered) to 100 (full left/right ping-pong; default 100) |
| Turn the red knob | `mix`: wet/dry mix from 0 (dry) to 100 (default 30) |
| T3 | Toggles the effect off and on; when switched off, existing echoes ring out while new input is muted |

The UI uses the base's blank page with the effect name, painting the four live parameter values in the knob colors and `off` while bypassed. The page handles no keys or knobs directly.

**Memory.** Allocates 1 MiB of working memory per active slot—about three seconds across two delay lines. The `reset` callback clears a slot's buffer on the display thread before its first audio block. Once the delay lines decay to silence while the effect is off, it skips processing entirely.

**Without the pack.** `ping` stands on the built-in `delay` effect. Patches or master settings saved with `ping` keep `delay`'s name and four knob values, bypassed. Without `ping.pack` (on open-field or stock firmware), they play dry. Reinstalling `ping.pack` restores `ping`.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, and card: level 10, frame callback `ping_frame`, no input callback, no folder, and one `ask` registering an effect named `ping` standing on `delay` with tails, declaring 42,000 cycles per call and 1 MiB of memory per slot, with four parameters and its `reset` and `shown` callbacks |
| `ping.cpp` | Effect DSP `ping_process` (runs the two delay lines on the audio thread), `ping_reset` (clears a slot's buffer), `ping_shown`, and the frame callback (paints the page) |
| `ping_card.s` | Pack card and `ask` generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |

It calls the base helpers `op1f_param_heard`, `op1f_paint_text`, and `op1f_log`, and requires the `op1f_level_10` capability symbol.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/ping/recipe.json --profile profiles/op1f-1.7.3.json --out out/ping.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
