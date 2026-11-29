# Example pack: dub

The levels 6 and 7 example for the base: a master-output audio echo whose settings are saved per tape. It does not patch the firmware or reference any firmware addresses. [Level 6](../../docs/level-6.md) and [level 7](../../docs/level-7.md) describe what those levels provide and use this pack as their running example.

**To hear it**: with `dub.pack` and `base.pack` in `packs`, hold **shift** and press the **metronome** key in any mode. Its page opens showing `dub`, three values, and three knob-colored bars. **It starts dry**, with `level` at 0, so audio passes through unchanged until you turn the third knob.

| On its page | Action |
| --- | --- |
| Turn the blue knob | `time`: echo delay from 1 to 8 sixteenth notes, synced to the tempo |
| Turn the second knob | `back`: feedback amount, 0 to 6 tenths |
| Turn the third knob | `level`: echo level, 0 to 10 (at 0, audio passes through unchanged) |
| Shift + metronome key | Closes the page |

While the page is open, it captures all four knobs so nothing underneath changes out of view. If the base could not allocate working memory or disabled the audio stage, the page reports the error in red and leaves the audio untouched.

**Per-tape settings.** Settings travel with each tape. Loading a tape restores that tape's echo; a new tape starts dry; copying a tape preserves the original's echo. Older tapes with no saved echo fall back to the values stored in `dub`'s hidden folder, `user/pf/dub/dub.bin` (not exposed in disk mode).

Shift + metronome is also used by `sketch` and `yoyo`. Because `dub.pack` sorts first alphabetically, `sketch` and `yoyo` cannot be opened while `dub.pack` is installed.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, and card: level 7, frame callback `dub_frame`, input callback `dub_input`, one hidden folder, and three `asks`: 1 MiB of working memory, a post-master-effect audio stage that depends on that memory and declares a budget of 40,000 cycles per call, and the per-tape member `dub_echo` |
| `dub.cpp` | Audio stage `dub_process` (runs the echo on the audio thread), input callback, frame callback (paints the page and reads/writes per-tape settings), and `dub_changed` (tracks when a tape is loaded or saved) |
| `dub_card.s` | Pack card, folder entry, and `asks` generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |

It calls the base helpers `op1f_memory`, `op1f_stage`, `op1f_value_get`, `op1f_value_set`, `op1f_page_show`, `op1f_page_close`, `op1f_paint_box`, `op1f_paint_text`, `op1f_read`, `op1f_write`, and `op1f_log`, and requires the `op1f_level_7` capability symbol.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/dub/recipe.json --profile profiles/op1f-1.7.3.json --out out/dub.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
