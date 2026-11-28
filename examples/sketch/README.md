# Example pack: sketch

The level 4 example for the base: a drawing canvas painted directly onto the framebuffer each frame. It does not patch the firmware or reference any firmware addresses. [Level 4](../../docs/level-4.md) describes what level 4 provides and uses this pack as its running example.

**To see it**: with `sketch.pack` and `base.pack` in `packs`, hold **shift** and press the **metronome** key in any mode. Its page opens with a black canvas, a small blue crosshair in the center, and the title `sketch 0` at the top with an ochre underline sized to the text width.

| On its page | Action |
| --- | --- |
| Turn the blue knob | Moves the crosshair horizontally, drawing a line behind it |
| Turn the second knob | Moves the crosshair vertically, drawing a line behind it |
| Press the red knob | Clears the canvas and deletes `sketch.bin` |
| Press the third knob | Switches to the same canvas on the base's blank page (without the title); press again to switch back |
| Shift + metronome key | Closes the page |

The canvas stores up to 256 line segments; once full, each new line overwrites the oldest. The title shows the current line count.

**Folder.** The card declares one visible folder, `sketch`, exposed in disk mode. When the page closes after changes, the pack saves the drawing to `sketch.bin` and reloads it on the next boot so the drawing persists. If disk mode is open, writing is deferred until disk mode closes.

Shift + metronome is also used by `dub` and `yoyo`. The pack whose filename sorts first receives the shortcut: with `dub.pack` installed, `sketch` cannot be opened, and with `sketch.pack` installed, `yoyo` cannot be opened. Keep only one of them on the unit at a time.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, picture, and card: level 4, frame callback `sketch_frame`, pictures, input callback `sketch_input`, one folder `{}` named after the pack, and no `asks` |
| `sketch.cpp` | Input callback (handles the open/close shortcut and all four knobs' turns and presses while the page is open) and frame callback (records lines, sets and measures the title text, paints the canvas and crosshair, and reads, writes, and deletes `sketch.bin`) |
| `sketch_card.s` | Pack card and folder list generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |
| `sketch_pictures.s` | Picture directory generated from `recipe.json` by `tools/pack_build.py pictures` (do not edit) |
| `sketchpad.svg.make` | Picture recipe: references the header and closing tag of the built-in tempo screen around a black rectangle and one title placeholder, `sketch_title` |

It calls the base helpers `op1f_picture`, `op1f_page_show`, `op1f_page_close`, `op1f_text_set`, `op1f_text_width`, `op1f_paint_line`, `op1f_paint_box`, `op1f_paint_mask`, `op1f_read`, `op1f_write`, `op1f_remove`, and `op1f_log`, and requires the `op1f_level_4` capability symbol.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/sketch/recipe.json --profile profiles/op1f-1.7.3.json --out out/sketch.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.

Deleting `sketch.pack` leaves `user/pf/sketch/` on disk, unused. Remove it in bootloader drive mode if you no longer need it.
