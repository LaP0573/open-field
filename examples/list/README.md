# Example pack: list

The level 3 example for the base: a dedicated folder on the unit's disk exposed in USB disk mode, file I/O in that folder, and text rendering on a custom page. It does not patch the firmware or reference any firmware addresses. [The base](../../docs/base.md), "Level 3: folders, files and text", describes what level 3 provides.

**Folder.** The card declares one folder, `list`. The base creates `user/pf/list/` on the unit's disk and exposes it in disk mode alongside `packs`, `fx`, and `lfo`. You can copy files into it or delete them from a computer.

**To see it**: with `list.pack` and `base.pack` in `packs`, hold **shift** and press the **help** key in any mode. Its page opens with a folder icon, the title `list: 3 files` (followed by `, 1 to 7` when there are more than seven entries), and up to seven filenames rendered in the firmware's font.

| On its page | Action |
| --- | --- |
| Turn the blue knob | Scrolls the list one row per step |
| Shift + help key | Closes the page |
| Any mode key | Closes the page and returns to that mode's screen |

**On page close**, the pack writes `list.txt` into the same folder with the folder path and the displayed filenames, one per line. It writes on the first close after boot, and after that only when the file list has changed. If disk mode is open, it waits and writes once disk mode closes, so the computer sees the new file on the next disk-mode connection. Because the first close creates `list.txt` inside the folder, the directory listing changes and the second close writes once more.

With `list.pack` installed, shift + help is handled by the pack instead of its stock firmware action.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, picture, and card: level 3, frame callback `list_frame`, pictures, input callback `list_input`, and one visible folder `{}` (named after the pack and mounted under that name) |
| `list.cpp` | Input callback (handles page keys and the blue knob while the page is open) and frame callback (reads the folder when the page opens or when disk mode closes underneath it, updates the text nodes, and writes `list.txt`) |
| `list_card.s` | Pack card and folder list generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |
| `list_pictures.s` | Picture directory generated from `recipe.json` by `tools/pack_build.py pictures` (do not edit) |
| `list.svg.make` | Picture recipe: references the header and closing tag of the built-in tempo screen around custom SVG elements with eight text placeholders (`list_title` and `list_row1` through `list_row7`) |

It calls the base helpers `op1f_picture`, `op1f_text`, `op1f_list`, `op1f_path`, `op1f_write`, `op1f_page_open`, `op1f_page_close`, and `op1f_log`, and requires the `op1f_level_3` capability symbol. The page lists up to the first 64 entries in the folder.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/list/recipe.json --profile profiles/op1f-1.7.3.json --out out/list.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.

Deleting `list.pack` leaves `user/pf/list/` on disk, unused. Remove it in bootloader drive mode if you no longer need it.
