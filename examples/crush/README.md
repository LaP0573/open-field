# Example pack: crush

An example of levels 8 and 10 of the base: a custom bitcrusher and sample-rate reducer added to the built-in effect lists. It does not patch the firmware or reference any firmware addresses. [Level 8](../../docs/level-8.md) describes the effect API, [level 10](../../docs/level-10.md) describes displaying live post-modulation parameter values, and both use this pack as an example.

**To hear it**: with `crush.pack` and `base.pack` in `packs`, hold **shift** and press **T3** on a synth or drum patch, then select `crush`. The list is alphabetical, so it appears near the top, just before `cwo`. Play to hear the crushed sound. It is also available on the master bus in the mixer effect list.

| On its page (T3) | Action |
| --- | --- |
| Turn the blue knob | `bits`: bit depth from 16 (nearly clean) down to 2 (default 8) |
| Turn the second knob | `rate`: sample-rate reduction, halving the rate at each step from 0 (native rate) to 6 (default 2) |
| Turn the third knob | `drive`: input gain into the crusher, 0 to 4, doubling in level per step (default 0) |
| Turn the red knob | `mix`: wet/dry mix from 0 (dry) to 100 (default 100) |
| T3 | Toggles the effect off and on, like built-in effects |

The UI uses the base's blank page with the effect name and paints the four live parameter values in the knob colors. Routing an LFO to a parameter updates its displayed number in real time. While the effect is off, the page displays `off`. The page handles no keys or knobs directly; the firmware manages the parameters and the page reflects their live values.

**Without the pack.** `crush` stands on the built-in `punch` effect. Patches saved with `crush` keep `punch`'s name and four knob values, bypassed. Without `crush.pack` (on open-field or stock firmware), those patches play dry. Reinstalling `crush.pack` restores `crush`.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, and card: level 10, frame callback `crush_frame`, no input callback, no folder, and one `ask` registering an effect named `crush` standing on `punch`, with a budget of 31,000 cycles per call, four parameters, and its `shown` callback |
| `crush.cpp` | Effect DSP `crush_process` (processes left and right channels independently on the audio thread with no state carried between blocks), `crush_shown` (tracks page visibility), and the frame callback (paints the page) |
| `crush_card.s` | Pack card and `ask` generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |

It calls the base helpers `op1f_param_heard`, `op1f_paint_text`, and `op1f_log`, and requires the `op1f_level_10` capability symbol.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/crush/recipe.json --profile profiles/op1f-1.7.3.json --out out/crush.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
