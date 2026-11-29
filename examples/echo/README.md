# Example pack: echo

The level 5 example for the base: a custom sequencer in the built-in sequencer list that repeats played notes. It does not patch the firmware or reference any firmware addresses. [Level 5](../../docs/level-5.md) describes what level 5 provides and uses this pack as its running example.

**To hear it**: with `echo.pack` and `base.pack` in `packs`, open the synth (or drum) sequencer list and select `echo` at the end of the list, after the seven built-in sequencers. Enable it and play. Every key sounds at the velocity you played, followed by tempo-synced repeats that drop by a quarter of the velocity each time. A held key is never cut short by its own echo, and retriggering a key starts a fresh echo. Incoming MIDI notes echo as well, including notes outside the keyboard's two octaves.

| On its page | Action |
| --- | --- |
| Turn the blue knob | Number of repeats, 0 to 7 (default 3) |
| Turn the second knob | Repeat interval: quarter, eighth (default), sixteenth, or thirty-second note |
| Sequencer key | Toggles the sequencer off and on, like the built-in sequencers; while the stock `SEQ OFF` notice is displayed, the page appears dimmed underneath it |

The UI uses the base's blank page and paints the two parameter values along with a row of fading dots for each echoing note.

**Folder.** Declares one hidden folder, `user/pf/echo/` (not exposed in disk mode), where `echo.bin` stores the two parameter values. It is read on the first frame and written either one second after a parameter change or when the page closes, never while disk mode is open.

If `echo.pack` is removed from the unit, the synth and drum fall back to their stock sequencer. Reinstalling the pack restores `echo` wherever it was previously selected.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, and card: level 5, frame callback `echo_frame`, input callback `echo_input`, one hidden folder, and one `ask` registering a sequencer named `echo` for synth and drum across all MIDI notes, with its `tick`, `key`, `run`, and `shown` callbacks |
| `echo.cpp` | Sequencer callbacks (`key` enqueues incoming notes, `tick` drains the queue and triggers repeats, `run` clears the queue on stop), input callback (handles the two knobs on the sequencer page), and frame callback (paints the page and persists `echo.bin`) |
| `echo_card.s` | Pack card, folder entry, and `ask` generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |

It calls the base helpers `op1f_note_on`, `op1f_note_off`, `op1f_mask`, `op1f_unmask`, `op1f_page_stand_in`, `op1f_paint_box`, `op1f_paint_mask`, `op1f_paint_text`, `op1f_read`, `op1f_write`, and `op1f_log`, and requires the `op1f_level_5` capability symbol.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/echo/recipe.json --profile profiles/op1f-1.7.3.json --out out/echo.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
