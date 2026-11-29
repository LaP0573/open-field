# The Base Pack

**The base** is the shared pack every other pack relies on: the file `base.pack`, in the folder `user/pk` of the unit like any pack file. It holds the interface every pack uses, ours and yours alike, and nothing made for one pack: a call every frame, pictures, a page of its own with keys and knobs, folders and files on the unit's disk, and text on its page (levels 1 to 3, on this page), then painting and pages that stack (level 4), a sequencer of a pack's own and the notes heard (level 5), a place in the sound and working memory (level 6), values kept in the unit's own tapes and sounds (level 7), an effect of a pack's own in the unit's lists of effects (level 8), a synth engine of a pack's own in the unit's list of engines (level 9), and the value as the sound plays it (level 10), each on a page of its own. After level 10 come parts with a mark of their own instead of a level: a page that holds its picture or redraws only its changed parts (bases 33 and 36), layers, rows of a pack's own in the unit's lists of effects and LFOs (bases 35 and 37), a cut the tape has lifted, dropped into the sample of a sound that plays a pack's engine (base 39), more working memory, from the unit's spare memory (base 41), and a wave an LFO layer may carry, called once a block to move an effect's or an engine's values (base 47). This page says what it offers, how a pack asks for it, and what it does not offer yet.

The base is a standard pack ([packs](packs.md)), built from `packs/base.json`. Two things make it special: **every unit running open-field requires it**, and its release string is shown on the boot screen. Without `base.pack`, no card-based pack runs and the boot screen displays `1.7.3 stock (4 need base)`.

| | |
| --- | --- |
| Name | `base` |
| Version | 43 |
| Release | `0.25` (the boot screen shows `1.7.3 - open-field 0.25`) |
| Level | 10 (exports `op1f_level_1` through `op1f_level_10`) |
| Interface number | 3 |
| On the start screen | Not listed by name; its release string is shown instead |
| Firmware patches | 66 ([the change list](changes.md), "The base, `base.pack`") |

Because the base is a pack file, upgrading it only requires copying a new `base.pack` into `user/pk`—no firmware reinstall is needed. The **loader**, our small resident component inside the firmware image, only reads, relocates, links, and patches pack files. It hands pack descriptors to the base and knows nothing about the base API itself.

## The card

A pack that uses the base API includes a **card**: a descriptor struct in its binary declaring what it needs. The base reads each card and dispatches callbacks accordingly. The base never hardcodes pack names, and card-only packs never reference firmware addresses.

Cards are generated from the pack recipe by `tools/pack_build.py card` rather than written by hand. For example, here is the card entry in `examples/wink/recipe.json`:

```json
"card": { "level": 1, "frame": "wink_frame", "pick": null, "pictures": true }
```

| Field | Description |
| --- | --- |
| `level` | Highest base API level the pack requires: 1 to 10 (see below) |
| `frame` | Callback invoked every display frame, or `null` |
| `pictures` | `true` if the base should serve SVG pictures from the recipe's `pictures` list |
| `pick` | Callback that maps a requested SVG filename to one of the pack's pictures at runtime, or `null` |
| `input` | Level 2: callback offered every key and knob event, or `null` |
| `folders` | Level 3: list of 0 to 8 pack folders ([below](#level-3-folders-files-and-text)) |
| `asks` | Level 4+: up to 16 additional resource requests: sequencers and note hooks ([level 5](level-5.md)), audio stages, working memory, stock screen overrides, and settings ([level 6](level-6.md)), persisted parameters ([level 7](level-7.md)), custom effects ([level 8](level-8.md)), and synth engines ([level 9](level-9.md)) |

The generated card assembly file is listed in the recipe's `sources` (for example, `examples/wink/wink_card.s`). Regenerate it into a new file with:

```bash
python -I tools/pack_build.py card --recipe examples/wink/recipe.json --out <the file to write>
```

`tools/pack_build.py check` inspects and prints a pack's card. At boot, the loader locates each pack's card from the last word of its header and passes all active cards to the base in filename order.

### The levels, and their marks

| Level | Additions | Card size | Required capability mark |
| --- | --- | --- | --- |
| 1 | Per-frame callback, stock and custom SVG pictures, SVG node helpers, logging | 44 bytes | `op1f_level_1` |
| 2 | Custom UI page with key and knob input | 48 bytes | `op1f_level_2` |
| 3 | Disk folders, file I/O, and dynamic text on pages | 56 bytes | `op1f_level_3` |
| 4 | [Page enhancements](level-4.md): stacked pages, blank paintable canvas, 2D drawing primitives, aligned/measured text, file deletion, key state queries, event thread info, and the `asks` array | 64 bytes | `op1f_level_4` |
| 5 | [Custom sequencer](level-5.md) in the stock sequencer list, plus note monitoring | 64 bytes | `op1f_level_5` |
| 6 | [Audio stages](level-6.md), working memory, and named stock picture overrides; from base 31, overrides that [yield](level-6.md#giving-way-base-31) to other packs; from base 32, pack [settings](level-6.md#settings-base-32) in the system menu | 64 bytes | `op1f_level_6` |
| 7 | [Persisted values](level-7.md) stored in stock tape and sound files | 64 bytes | `op1f_level_7` |
| 8 | [Custom effects](level-8.md) in stock instrument and master effect lists, plus a shared effect registry usable by other packs | 64 bytes | `op1f_level_8` |
| 9 | [Custom synth engines](level-9.md) in the stock engine list, with bundled presets in the sound browser | 64 bytes | `op1f_level_9` |
| 10 | [Modulated parameter values](level-10.md) including LFO movement, for UI rendering | 64 bytes | `op1f_level_10` |

A **mark** (capability symbol) is a linker symbol that advertises a base capability. It is never called or read. The generated card source automatically imports the mark for its declared level. If the installed `base.pack` does not export that mark, the loader skips the pack, logs `nobody offers the name it needs, op1f_level_3`, and counts it as left out on the boot screen. If `base.pack` is missing altogether, card-based packs are skipped the same way.

Every base exports all marks up through its current level, so packs built for older levels continue to run unchanged. **Cards only grow by appending fields**: levels 1–4 append fields at the end of the struct, and from level 4 onward the card stays 64 bytes while new levels add new `asks` kinds. Level 10 adds neither fields nor `asks` kinds; its mark simply indicates the extra helper is available.

### After level 10: parts with a mark of their own

Starting with base 33, new capabilities are added without incrementing the level beyond 10. Each feature adds helpers, `asks` kinds, or flags behind existing ones along with its own capability mark. The card stays at level 10 and 64 bytes. On an older base, a pack importing that mark is skipped by the loader with a log message naming the missing symbol, just like a level mark.

| Base | Additions | Capability mark |
| --- | --- | --- |
| 33 | [A page that holds its picture](held-page.md): the unit draws nothing of the page in the next frame, and the pack repaints what changed | `op1f_hold_1` |
| 34 | The unit's logs in the disk mode, in a folder `logs` ([methods](methods.md), "The log"). Nothing for a pack to ask | none |
| 35 | [Layers](layers.md): an effect or an LFO kind of the pack's own as a row in the unit's own lists, riding over the unit's own effect or LFO, which plays under it as always. And for every pack's effect, the list opens on its row | `op1f_layer_1` |
| 36 | [A held page whose changed parts are drawn again](held-page.md#redrawing-only-the-parts-that-changed-base-36): the pack names the rectangles that changed and the parts of its picture there | `op1f_parts_1` |
| 37 | [Drum sounds ride an LFO layer](layers.md#an-lfo-layer) too, when it says so | none: `op1f_layer_start` answers for a drum's place |
| 38 | An effect switched off for its cost plays again after a new pick, and the runs of effects inside packs are handed on once no place runs them ([level 8](level-8.md)); no canvas while the base's own top page is up ([level 4](level-4.md)) | none |
| 39 | [A sound's sample](sample.md): a cut the tape has lifted, dropped by the unit into the sample of a synth sound that plays the pack's engine, as its sampler takes one and kept over a restart; and any synth or drum sound's sample read | `op1f_sample_1` |
| 40 | Ready for the loader N2, which takes more pack files: the base reads that loader's numbers and offers it a second, longer list of cards ([below](#base-40-and-the-next-loader)). Under the first loader, N1, a unit runs as on base 39, but for one thing: a folder with too many pack files can still take a change that does not add files. Nothing for a pack to ask | none |
| 41 | [More working memory](level-6.md#working-memory): the unit's spare memory first, then its heap as before; up to 32 MiB an ask and 64 asks in all | `op1f_memory_2`, for a pack that cannot do without these limits |
| 42 | N2's longer list of cards: the base serves up to 128 of them ([below](#base-40-and-the-next-loader)). Under N1 a unit runs as on base 41. Nothing for a pack to ask | none |
| 43 | [A drum engine](drum-engine.md): a pack's engine in the drum's engine list, riding the drum sampler; picked, its page stands on T1 with the keys and knobs offered to it first, and the drum sound's file keeps its name; from base 47 the base takes up to 128 of them from all packs | `op1f_drum_engine_1` |
| 47 | [An effect's working memory is given back](level-8.md#working-memory) once nothing plays the effect there, and handed out again: browsing the unit's lists no longer uses it up. The base may hold 224 blocks for the packs' effects and engines at once, where it could take 16 a session (base 46: and one an engine). Nothing for a pack to ask | none |
| 47 | [An LFO layer's wave](layers.md#an-lfo-layers-wave-base-47): a function of the pack's, called once a block for a place that rides the layer, which moves the effect's four knob values and a pack engine's eight for that block | `op1f_wave_1` |
| 47 | Up to 128 [drum engines](drum-engine.md#the-ask) of all packs together, each its own entry of the drum's engine list; one pack held the one drum engine before. Nothing for a pack to ask | none |
| 48 | An engine's [own sounds](level-9.md#your-engines-own-sounds) follow the unit's check before a sound is added when a pack has replaced that check: the base asks that check instead of holding the count to 500 (100 with the classic content) less 20, which stays the rule under the unit's own check. Nothing for a pack to ask | none |
| 49 | Up to 128 [effects of packs](level-8.md#limits-in-one-place) in all, ids 15 to 142 of the unit's lists of effects (16 before, 15 to 30); the start's lines past the 16th effect are one line; the base's memory holds 448 blocks for the packs' effects and engines (224 before). A sound keeps its effect by name. A pack that reads `op1f_rack_list` reads `count`, never a number of its own. Nothing else for a pack to change | none |

A pack with a card does not need to list `base` in its recipe's `works_with`—the level mark handles that dependency. The four packs in [open-field-packs](https://github.com/LaP0573/open-field-packs) (`8 tracks`, `fx train`, `lfo`, and `sidechain`) only list each other in `works_with` for symbols they exchange directly (`8 tracks` with `sidechain`, and `fx train` with `lfo`).

### Base 40 and the next loader

Base 40 adds support for loader N2, which has been the default on the install page since 2026-11-26. Under loader N1, the base management endpoint behaves as before. Packs do not need any changes for either loader.

- **Optional `op1f_loader_2` import.** N1 does not export this symbol, so it resolves to 0. N2 exports the address of a 6-word info struct: struct size in bytes, loader generation, pack memory pool base address, pool size in bytes, maximum pack files scanned, and maximum card slots.
- **Dynamic limits in the management door.** The base reads the pool address, pool size, and maximum file count from `op1f_loader_2`, falling back to N1's limits (2,031,616 bytes and 32 files) when absent. It now tracks up to 192 files in `user/pk`. Starting in base 40, any operation that does not increase the file count is permitted even if the folder already exceeds the limit, so an overloaded unit can still delete packs or update `base.pack`.
- **`hello 04` handshake.** Returns the 68 bytes of `hello 03` plus 8 additional bytes: loader generation (1 for N1, 2 for N2), maximum pack files, and memory pool size in bytes. `hello 03` is unchanged. A base older than 40 replies to `hello 04` with the original 68 bytes, and the web page assumes N1's limits.
- **Extended card list (`op1f_cards_2`).** Base 40 exports a second 128-slot card list. Loaders that support it (N2) populate both lists, and base 42+ serves up to 128 cards from it (bases 40 and 41 serve the first 32). Under N1, the base serves the original 32-slot list.
- **Paginated `user/pk` listing.** Starting in base 42, the directory listing command accepts a starting index from 0 to 191 so the web page can fetch all 192 entries in chunks. Older bases only list the first 64.

### The words a pack includes

`module/build_r6e_card.h` is the authoritative C/C++ header for the base API. It defines the card struct, frame and input event structs, all `asks` kinds, and every helper from levels 1–10 and post-level-10 extensions, along with the allowed calling thread for each. It contains no firmware addresses. If this document and the header ever disagree, the header is authoritative.

## The examples, one or two for each level

| Example | Level | What it demonstrates | How to trigger it |
| --- | --- | --- | --- |
| [`wink`](../examples/wink/README.md) | 1 | Per-frame callback and one SVG override: a blinking red dot on the tempo screen | Press the metronome key |
| [`yoyo`](../examples/yoyo/README.md) | 2 | Custom UI page with key and knob handling | Shift + metronome; blue knob moves the yoyo |
| [`list`](../examples/list/README.md) | 3 | Dedicated folder exposed in USB disk mode, plus dynamic text on a page | Shift + help; blue knob scrolls |
| [`sketch`](../examples/sketch/README.md) | 4 | Drawing board: per-frame canvas painting, centered/measured text, file deletion | Shift + metronome; blue and second knobs draw |
| [`echo`](../examples/echo/README.md) | 5 | Custom sequencer in the stock sequencer list that repeats played notes in time | Select `echo` in the sequencer list and enable it |
| [`dub`](../examples/dub/README.md) | 6 & 7 | Master echo using 1 MiB of working memory, with settings saved per tape | Shift + metronome; third knob raises echo wet level |
| [`crush`](../examples/crush/README.md) | 8 & 10 | Bitcrusher effect in the stock effect lists, riding on `punch` | Shift + T3 on a sound, select `crush`; T3 opens its page |
| [`ping`](../examples/ping/README.md) | 8 & 10 | Beat-synced ping-pong delay riding on `delay`, with tail ring-out on bypass | Open the mixer master effect list, select `ping`; T3 opens its page |
| [`pluck`](../examples/pluck/README.md) | 9 & 10 | Karplus-Strong plucked string synth engine, 8 parameters, per-voice memory, 2 bundled presets | Shift + T1 on a synth sound, select `pluck`; T1 opens its page |
| [`fold`](../examples/fold/README.md) | 9 & 10 | Stereo wavefolder synth engine with 2 bundled presets | Shift + T1 on a synth sound, select `fold`; T1 opens its page |

`dub`, `sketch`, and `yoyo` all bind Shift + metronome. Because events are offered in filename order, only the earliest file alphabetically receives the shortcut, so install only one of those three at a time. The level 8 and 9 examples bind no global shortcuts—they appear directly in the stock lists and display live modulated parameter values on their pages (level 10).

None of these examples patch firmware code or reference firmware addresses. Running `python -I tools/build_all.py` builds them all into `out/examples/`, and each example's README gives the command to build it standalone. See [a first pack](first-pack.md) for a walkthrough of `wink`.

## Level 1: a call every frame

The display thread renders at roughly 60 Hz. Before each frame is presented, the base's frame hook runs, invoking **each card's frame callback in filename order** (including the four packs from open-field-packs) and then updating its own screens so changes made during the frame appear immediately.

A frame callback receives an `Op1fFrame` pointer and returns `void`:

```cpp
extern "C" void wink_frame(const Op1fFrame* now) OP1F_NAMED("wink_frame");
```

| Field | Description |
| --- | --- |
| `bytes` | Struct size in bytes: 28 at level 1, 32 at level 2, 36 at level 3, 40 from level 4 onward. Newer bases may append fields; check `bytes` if needed |
| `frame` | Monotonic frame counter maintained by the base |
| `ms` | Milliseconds elapsed since the base's first frame (updated once per frame) |
| `mode` | Current unit mode: `0` synth, `1` drum, `2` tape, `3` mixer. Packs with a sequencer also see `7` while the sequencer screen is active ([level 5](level-5.md)) |
| `screen` | Active screen ID (the tempo screen is `42`) |
| `shift` | Non-zero while Shift is held |
| `popup` | Non-zero while the power-off popup is displayed (last opportunity to flush a log line) |
| `page` | Level 2: pointer to the card whose custom page is currently visible, or `0` ([below](#level-2-a-page-with-keys-and-knobs)) |
| `disk` | Level 3: non-zero while USB disk mode is active ([below](#the-disk-mode)) |
| `canvas` | Level 4: pointer to the current frame's framebuffer for 2D drawing ([level 4](level-4.md), "Painting"). From base 38 onward, `0` while the base's own top page is requested or active |

Rules for frame callbacks:

- **Return quickly every frame.** The display stalls for the duration of the callback. All built-in open-field frame work combined takes 0.5–1 ms.
- **Never block or hang.** A frame callback that never returns freezes the display permanently with no log message identifying the culprit. Booting while holding the Help key recovers from this ([packs](packs.md), "The safe start").
- The base profiles every callback and logs aggregate timing every 256 frames: `cards: 'wink' frame call: 256 calls, 2216 us in all, 1 least, 585 most`. Slow packs are reported in the log, not disabled. Measured durations include preemption by higher-priority threads.
- Logging is safe here, making the frame callback the right place to report counters incremented on other threads.
- Assembly frame callbacks must preserve all callee-saved registers required by the Blackfin ABI ([methods](methods.md), section 7).

## Level 1: pictures

Stock screens load their SVG artwork by filename. The base hooks the firmware's SVG loader: if a pack provides an entry for a requested filename, the base builds and supplies it; otherwise the firmware loads the stock asset normally. This mechanism powers both stock screen modifications and custom pack pages.

**Resolution order.** The base queries cards in pack filename order, checking each pack's `pick` callback first. Level 6+ cards only intercept stock screen names they explicitly declare ([level 6](level-6.md), "Pictures that take a place"), so private SVGs cannot accidentally shadow stock screens. The first matching pack serves the asset, unless it yields: starting in base 31, a pack can mark overrides as yielding so another pack takes precedence ([level 6](level-6.md), "Giving way"). For example, a recolor of the signal-flow screen can coexist with a pack that hosts an interactive UI on that screen without either pack knowing about the other. If two non-yielding packs claim the same filename, the earlier file alphabetically wins and the base logs the conflict.

**Private pack pictures.** For a custom UI page, choose a filename the firmware never requests. Call `op1f_picture(card, name)` to look it up exclusively in that pack's picture directory and parse it into a firmware SVG **document**, whose elements can then be queried by `id`.

**The `pick` callback.** If specified on the card, `pick` is called before searching the pack's picture directory. It receives the requested filename and returns the picture name to load from the pack, or `0` to decline. It runs whenever the firmware loads an SVG—during boot, when loading a tape, or when opening a base page—and later calls do not always occur on the display thread. Keep `pick` read-only, fast, and limited to atomic single-word shared state.

**Recipe-based pictures (no stock assets bundled).** A pack never embeds stock OP-1 Field SVGs or derivatives of them. Instead, it embeds *build instructions*, and the base assembles the SVG on the unit at runtime from the unit's own stock files. Two instruction formats exist, identified by their header line.

*Format 1* takes a single stock SVG and inserts custom SVG markup right before its closing tag. Here is `examples/wink/tempo.svg.make` in full:

```
op1f picture 1
size 44094
from tempo.svg 43996 eb050950
add end 98
<circle id="wink_dot" fill="#E52817" stroke="#E52817" stroke-width="2" cx="228.8" cy="30" r="3"/>
```

This starts from the stock tempo screen (43,996 bytes, CRC-32 `eb050950`) and appends a 98-byte red dot named `wink_dot`.

*Format 2* assembles an SVG sequentially from slices of up to eight stock SVGs (copied verbatim or scaled/translated) interleaved with custom SVG fragments:

| Directive | Meaning |
| --- | --- |
| `op1f picture 2` | Format 2 header |
| `size N` | Exact byte length of the assembled SVG |
| `from NAME BYTES CRC` | Declares a source stock SVG by filename, byte size, and CRC-32 (up to 8 sources, indexed from 0) |
| `c S OFFSET LENGTH` | Copies `LENGTH` bytes from source `S` starting at `OFFSET` verbatim |
| `m S OFFSET LENGTH SCALE DX DY` | Copies the same slice while transforming coordinates: `x' = SCALE/1000 · x + DX/1000` (and likewise for `y`) |
| `a BYTES` | Appends the next `BYTES` literal bytes from the instruction stream |

`examples/yoyo/yoyo.svg.make` and `examples/list/list.svg.make` use Format 2 to reuse the SVG header and closing tag from `tempo.svg` around custom vector artwork.

Every `from` directive checks the stock file's exact size and CRC-32. If the stock file on a unit does not match, the base refuses to assemble the picture, falls back to the stock screen (or declines to build the custom page), and logs the mismatch.

`tools/picture_make.py` implements the same assembler on the host so you can validate instructions and render the output locally against a copy of your unit's `content/display` folder (stored outside the repository):

```bash
python -I tools/picture_make.py check --instructions examples/list/list.svg.make --display <a copy of your unit's content/display>
```

**Firmware SVG parser constraints.** The stock SVG parser only supports the subset of SVG used by Teenage Engineering's own assets. Unsupported constructs can hang the unit at boot without an error message:

- Path commands: `M L H V C S` and `z` (case-insensitive). **No arc commands (`A`/`a`).**
- Use only elements, attributes, and values present in stock SVGs. There is no `display` attribute; toggle visibility from code with `op1f_show`.
- `<text>` elements are not supported. Static labels must be vector paths; dynamic text uses `op1f_text` ([below](#text)).
- Use colors from the stock palette (`content/display/palette.svg`) to match the native UI.
- Maximum assembled SVG size is 1 MiB. The base rejects any card whose directory contains a larger picture.
- Avoid `_x` in element `id` attributes unless it starts an Illustrator-style hex escape like `_x2D_` (for `-`). Names such as `knob_x`, `knob_x1`, or `my_xml_page` crash the firmware at boot with an on-screen error.
- Keep numeric literals to at most 4 decimal places (`1.2345` passes; `1.23456` crashes at boot).
- `matrix(...)` requires 6 numbers; `translate(...)` and `scale(...)` require 2 numbers separated by a comma or space (`translate(10)` crashes at boot).

`tools/picture_make.py check` rejects SVGs violating the last three rules and reports the offending `id`, number, or transform.

Generate a pack's picture directory assembly source (for example `examples/wink/wink_pictures.s`) from its recipe into a new file with:

```bash
python -I tools/pack_build.py pictures --recipe examples/wink/recipe.json --out <the file to write>
```

## Level 1: the helpers

Calling any base helper adds an imported symbol to the pack, which the loader resolves against `base.pack`. Helper symbol names sort alphabetically after capability marks, so on an outdated base the loader reports the missing level mark first.

| Helper | Description | Allowed threads |
| --- | --- | --- |
| `op1f_log(level, file, line, format, ...)` | Writes a line to the unit log. `level`: `1` error, `2` warning, `3` info. The tag is extracted from `file` between the last `/` and `.` | Frame callback only (never an input callback) |
| `op1f_ms()` | Milliseconds since the base's first frame | Any thread |
| `op1f_screen(number)` | Returns the SVG document for stock screen `1`–`85`, or `0` if not yet initialized (retry on a later frame) | Display thread |
| `op1f_node(document, name)` | Finds an element in `document` by its `id`, or returns `0` | Display thread |
| `op1f_show(part, on)` | Shows (`on != 0`) or hides (`on == 0`) an element and its children | Display thread |
| `op1f_move(part, matrix)` | Applies an affine transform to an element. `matrix` holds 9 fixed-point integers in 1/1024ths: `[1024, 0, 0, 0, 1024, 0, 1024*x, 1024*y, 1024]` translates by `(x, y)` pixels | Display thread |
| `op1f_picture(card, name)` | Assembles and parses one of the pack's own SVGs into a document, or returns `0` | Display thread |

**Call `op1f_picture` once per picture and cache the result**, even if it returns `0`. Every call reads the `.pack` file, allocates memory, and logs an error on failure. The base tracks up to 8 documents per card for page display and `op1f_text`.

Log lines are truncated around 260 characters (including the logger prefix). Avoid logging every frame; log only when state changes.

## Level 2: a page with keys and knobs

Because only one screen is displayed at a time, the base shares screen 77 across all packs (including `fx train`). Packs never reference screen numbers directly. Level 4 extends this with stacked pages ([level 4](level-4.md), "Pages that stack").

To display a custom page, load your SVG document with `op1f_picture`, cache any node handles with `op1f_node`, and open the page:

| Helper | Description | Allowed threads |
| --- | --- | --- |
| `op1f_page_open(card, document)` | Opens a custom page displaying `document` in the current mode, replacing the mode's screen. Returns non-zero if the request was accepted | Frame callback or input callback |
| `op1f_page_close(card)` | Closes the page if it is currently active, restoring the mode's screen | Frame callback or input callback |

- Requests take effect on the base's next frame and become visible the frame after. While active, `now->page` points to your card—**compare `now->page` against your card's address to check whether your page is currently visible.**
- A page closes when the pack calls `op1f_page_close`, **when the unit switches modes**, or when another pack opens its page (last opener wins).
- A pending open request can be silently dropped if the mode changes before the next frame. Always rely on `now->page` as the source of truth.
- **Open pages in response to an input event**, never unconditionally every frame—otherwise you will immediately close every other pack's page.
- `document` must be a document created by `op1f_picture` for the same card; otherwise `op1f_page_open` returns `0`. The base never frees the document, and the pack may update its nodes on every frame whether visible or hidden.
- A pack with no `input` callback can still open a page from its frame callback; all keys and knobs simply pass through to the firmware.

### Keys and knobs

A card's `input` callback is offered every key and encoder event **before the firmware's mode handler**:

```cpp
extern "C" int yoyo_input(const Op1fInput* e) OP1F_NAMED("yoyo_input");
```

Return non-zero to consume the event (suppressing it from later packs and the stock firmware), or `0` to pass it through.

**Dispatch order.** Events are offered first to the pack whose page is currently open, then to all remaining cards with an `input` callback in pack filename order, until one consumes the event. Unclaimed events continue to the stock firmware.

**Matched key-up routing.** Whichever pack consumes a key-down event automatically receives the matching key-up event (regardless of what it returns for the key-up), and no other pack sees it. Key-up events whose key-down went to the firmware go straight to the firmware.

| Field | Description |
| --- | --- |
| `bytes` | Struct size in bytes: 36 at level 2 |
| `what` | `OP1F_DOWN`, `OP1F_DOWN_SHIFT` (pressed while Shift was held), `OP1F_UP`, or `OP1F_TURN` |
| `key` | Key ID, or encoder index for `OP1F_TURN`: `0` blue, `1` ochre/second, `2` grey/third, `3` orange/red |
| `turn` | Encoder delta for `OP1F_TURN`: 1024 per detent, positive clockwise |
| `mode`, `screen`, `shift` | Same values as in `Op1fFrame` |
| `mine` | Non-zero if this pack's page is currently displayed |
| `record` | Pointer to the firmware's 16-byte key-down record: key ID, velocity/value (`127` for buttons, or strike velocity for piano keys), and two timestamp words. `0` for `OP1F_UP` and `OP1F_TURN`. Valid only for the duration of the callback—copy what you need and never retain the pointer |

| Key IDs | Controls |
| --- | --- |
| 0 | Help |
| 1 | Metronome |
| 2–5 | Synth, Drum, Tape, Mixer |
| 6–9 | T1–T4 (four keys below the screen) |
| 10 | Lift |
| 11 | Drop |
| 38 | Shift |
| 54–57 | Encoder click (synthetic down+up generated when an encoder is pressed and released without turning) |
| 61–64 | Encoder press and release |

**Shortcut conflicts.** Packs choose their own shortcuts freely; there is no central registry. If two packs claim the same key combination, **the pack whose filename sorts earlier wins**. Stock-level hooks in `8 tracks`, `sidechain`, `fx train`, and `lfo` run inside mode code, so a card's input callback gets first priority over them:

| Shortcut | Used by |
| --- | --- |
| Hold Tape + T1–T4; hold Mixer | `8 tracks` |
| Shift + Mixer | `sidechain` |
| T3 and encoders on a synth/drum sound riding `fx train`'s `train` row | `fx train` (v18+; Shift + T3 remains stock) |
| T4 and encoders on a synth/drum sound riding `lfo`'s `ufo` row | `lfo` (v12+; Shift + T4 remains stock) |
| Shift + Metronome | Examples `dub`, `sketch`, and `yoyo` (earliest filename wins) |
| Shift + Help | Example `list` |

**Unhandled controls still reach the underlying mode.** While your page is visible, any key or encoder you do not consume is still processed by the hidden stock screen (for example, adjusting mixer levels or effect parameters unseen). If your page should own all four encoders, consume all four while `e->mine` is non-zero. The examples intentionally consume only the specific keys and encoders they use.

### The threads

- **Frame callbacks run on the display thread.** They may log and (at level 3+) perform file I/O.
- **Input callbacks run on the key-handling thread, never the display thread.** For musical keyboard keys, the firmware may dispatch events directly on the thread that generated them, **which can be the audio thread**. Therefore, an input callback must follow audio-thread rules: no logging, no blocking, no firmware calls, and fast return. Record state or counters and let the frame callback act on them. The only helpers safe to call from `input` are `op1f_page_open`, `op1f_page_close`, and (from base 39, on the key thread) `op1f_sample_drop`, which enqueues a drop request asynchronously ([your engine's sample](sample.md)).
- Share only atomic single words between `input` and `frame`, never multi-word structs, since either thread can preempt the other mid-update. See `examples/yoyo/yoyo.cpp` for this pattern.

## Level 3: folders, files and text

### Folders: none, one or several

**Most packs do not need a folder.** If a card declares no folders, nothing on disk is created for it. A pack that stores settings or user-supplied files can declare **0 to 8 folders** in its card:

| Field | Description |
| --- | --- |
| `name` | Folder name exposed to the host computer in USB disk mode, alongside `synth`, `drum`, `tapes`, `mixdown`, `packs`, `logs`, and other packs' folders (for example, `fx train` exposes `fx` and `lfo` exposes `lfo`) |
| `place` | Subdirectory under `user/pf/` on the unit's internal storage |
| `shown` | Whether the folder appears in USB disk mode. Setting `false` creates a private folder (e.g., for internal settings) |

Fields with sensible defaults may be omitted: for a single folder, `name` defaults to the pack's name, `place` defaults to `name`, and `shown` defaults to `true`. File helpers reference folders by 0-based index in this array.

**No folders.** Level 1 and 2 cards have none. A level 3 card that only needs `op1f_text` omits `folders` or sets it to `[]`:

```json
"card": { "level": 3, "frame": "clock_frame", "pick": null, "pictures": true, "input": "clock_input", "folders": [] }
```

**One folder** (as in `examples/list/`). An empty object `{}` derives all fields from the pack name: `list` at `user/pf/list/`, visible in disk mode:

```json
"folders": [ {} ]
```

**Multiple folders.** Specify each entry explicitly. Here folder `0` is visible to the host and folder `1` is private:

```json
"folders": [ { "name": "grooves", "place": "grooves" }, { "name": "settings", "place": "groove-settings", "shown": false } ]
```

This creates `user/pf/grooves/` (shown as `grooves`) and `user/pf/groove-settings/` (hidden), accessed as folder `0` and folder `1`.

**Naming constraints.** Both `name` and `place` must be 1–15 characters from `A`–`Z`, `a`–`z`, `0`–`9`, space, `_`, `-`, and `.`. They cannot start with a space, `.`, or `-`, and cannot end with a space or `.`. Both the build tool and the base reject invalid names.

**Conflict resolution.** Conflicts are resolved in pack filename order, then folder list order, **case-insensitively** (since the host filesystem is case-insensitive):

- **Duplicate `name`** matching a stock folder (`synth`, `drum`, `tapes`, `mixdown`), the loader folder (`packs`), the base folder (`logs`), or an earlier shown folder: the folder is hidden from disk mode and the conflict is logged, but the pack still owns its directory on disk.
- **Duplicate `place`** matching an earlier folder: the folder is rejected and logged; file helpers return `OP1F_NO_FOLDER` for that index.

Conflicts within a single pack are rejected at build time.

**Creation timing.** On the base's first frame—before any pack frame callback runs—the base creates `user/pf/` and each valid pack folder, logging one line per folder:

```
folders: 'list' folder 1 of 1, 'list' at user/pf/list/: shown in the disk mode, already on the disk
folders: 1 folder(s) of 1 card(s): 1 shown in the disk mode, 0 the pack's alone, 0 not the pack's, 0 more than the base holds
```

Folders remain on disk if a pack is removed. Nothing reads them, and they can be removed from a computer using the bootloader's USB drive mode.

### The disk mode

Users access pack folders through the unit's normal USB disk mode (plug in USB, press COM, and mount the unit as a drive):

- **Each visible folder appears at the drive root**, alongside the stock folders, `packs`, other packs' folders, and (since base 34) `logs`, which exposes the unit's log files ([methods](methods.md), "The log").
- **Flat, single-level listing:** files with names of 1–39 plain ASCII characters not starting with `.` are shown, up to the first 64 files. Subdirectories inside a pack folder are hidden.
- **Host read, write, and delete:** deleting removes the file from disk. Newly copied files must satisfy the same naming rules or they are rejected. An interrupted copy leaves an empty file that can be deleted from the host.
- **Static snapshot:** the firmware builds the virtual directory tree once when disk mode opens. Files created by a pack afterward appear the next time disk mode is entered.

While disk mode is active, `now->disk` is non-zero and **the host owns the folders**. `op1f_write` returns `OP1F_NOT_NOW`, while `op1f_read` reads what is currently on disk. When `now->disk` transitions back to `0`, the host may have added, modified, or deleted files; packs that cache file contents should reload them then.

The base logs both the directory snapshot and each file uploaded by the host:

```
folders: the disk mode shows 'list' with 1 of the 1 file(s) of user/pf/list/ (listed); 0 more, 0 folder(s) inside and 0 other name(s) not shown
folders: the computer brings a new file, user/pf/list/note 01.txt: a place is made for it
```

### Files

Pack files are untyped byte arrays. Packs address them by `(folder_index, filename)`, never by raw disk paths.

| Helper | Description |
| --- | --- |
| `op1f_list(card, folder, names, room)` | Writes null-terminated filenames from `folder` sequentially into `names` (up to `room` bytes) in filesystem order, applying the same filters as disk mode (skipping subdirectories, leading dots, and names over 39 characters). Returns the number of filenames written |
| `op1f_read(card, folder, name, buffer, room)` | Reads the entire file into `buffer`. Returns the byte count (`0` for an empty file) |
| `op1f_write(card, folder, name, data, bytes)` | Writes `bytes` bytes to `name` (creating or replacing it). Returns `bytes` on success. Maximum size: 1 MiB |
| `op1f_path(card, folder, name, out, room)` | Writes the null-terminated internal disk path (e.g. `user/pf/list/list.txt`, or the folder path if `name` is `0`) into `out` for logging or UI display |

**Error return codes.** On failure, file helpers return a negative error code:

| Code | Cause |
| --- | --- |
| `OP1F_NO_FILE` (-1) | `op1f_read`: file does not exist (not logged) |
| `OP1F_TOO_LARGE` (-2) | `op1f_read`: file exceeds `room` bytes (nothing read). `op1f_path`: `room` is too small for the path |
| `OP1F_NOT_NOW` (-3) | Called outside this pack's own frame callback, or `op1f_write` called while disk mode is active |
| `OP1F_NO_FOLDER` (-4) | Card is inactive, or `folder` index is invalid / was rejected |
| `OP1F_BAD_NAME` (-5) | Filename is empty, over 39 characters, starts with `.`, contains `/`, or contains non-ASCII/control characters |
| `OP1F_FAILED` (-6) | Underlying filesystem error (the failing step is logged) |

**Frame-callback restriction.** `op1f_list`, `op1f_read`, and `op1f_write` return `OP1F_NOT_NOW` unless called synchronously from the requesting pack's own frame callback on the display thread. This guarantees the key and audio threads never touch storage. If an input callback needs to trigger a read or write, set a flag word and perform the I/O in the frame callback. `op1f_path` may be called from any thread once the base's first frame has initialized folders.

**Atomic writes.** `op1f_write` writes to a temporary file under `tmp/`, verifies the written size, and renames it over the target—matching how the stock firmware writes files—so a file is never left half-written. All failed writes and the first few successful writes are logged:

```
files: 'list' wrote user/pf/list/list.txt, 45 bytes: it landed (1 written since the start)
```

**Avoid unnecessary I/O.** File operations run synchronously on the display thread and stall rendering for a few milliseconds. Read files once (on the first frame, when opening a page, or after disk mode closes) and write only when data actually changes. For example, `examples/list/list.cpp` scans its folder when opened or when disk mode closes, and writes `list.txt` on page close only if the list changed and `now->disk == 0` (deferring the write until disk mode closes).

### Text

`op1f_text(document, part, text, width)` renders dynamic text into a placeholder element of a document loaded with `op1f_picture`, using the stock UI font.

- **Placeholder element:** a group (`<g id="...">`) containing a stroked `<path>`. The path's top-left corner sets the text origin, and its stroke color sets the text color. In `examples/list/list.svg.make`, each row is a 15-pixel vertical stroke:

```
<g id="list_row1"><path fill="none" stroke="#CDD0C2" stroke-width="1.3" stroke-linecap="square" d="M56,61V46"/></g>
```

- On first use, the placeholder is converted into a text element permanently. Subsequent calls update the string only when it changes.
- `width`: maximum width in pixels before truncating with an ellipsis mark (`0` uses the screen width). Passing an empty string clears the text.
- **Lowercase only.** The stock font has no uppercase glyphs; uppercase ASCII letters render as lowercase. Bytes outside printable ASCII (`0x20`–`0x7E`) render as `?`.
- Returns `1` on success, or `0` on failure (invalid document/part, placeholder is not a group with a stroked path, part `id` exceeds 23 characters, text pool exhausted—512 global / 256 per pack—or called outside a frame callback). Initial refusals are logged.
- Level 4 adds center/right alignment, width measurement, and repositioning ([level 4](level-4.md), "Text, placed and measured").
- **Frame callback only**, on the display thread.

## The lines the base writes into the log

Base log lines report pack loading, runtime behavior, and performance. Each line starts with a timestamp, severity letter, and tag.

| Tag | Prefix | What it reports |
| --- | --- | --- |
| `op1f_cards` | `cards:` | The cards the loader handed over, each card's level and what it asks for; a picture two packs carry, and which serves it; then, every 256 frames through a gate, each frame function's time |
| `op1f_cards` | `page:` | A page opened, with the mode, and closed, with why; from base 33, a page that holds its picture ([held pages](held-page.md#the-lines-the-base-writes)) |
| `op1f_cards` | `input:` | The keys and turns that came, and how many packs took; at each change of screen, the last key down and up |
| `op1f_folders` | `folders:` | Each folder's place and whether it is shown; what the disk mode shows; each file the computer brings or deletes |
| `op1f_folders` | `files:` | A write that landed, a write or read that failed, a call that was refused |
| `op1f_text` | `text:` | A text made of a part, or refused |
| `op1f_cards` | `paint:` | Level 4: a pack's paint calls that were refused |
| `op1f_seq` | `seq:` | Level 5: the packs' sequencers in the unit's list, the choice of each instrument, each sequencer's period |
| `op1f_notes` | `notes:` | Level 5: the packs that hear the notes |
| `op1f_stages` | `stage:` | Level 6: each sound stage, its cost, and why one was left aside or switched off |
| `op1f_memory` | `memory:` | Level 6: the working memory given, or refused |
| `op1f_options` | `options:` | Level 6, from base 32: the packs with settings, how many values were read from the file, where each pack's settings show, a pack whose category was full, each write of the file, a pack's own settings page opened |
| `op1f_keeps` | `keeps:` | Level 7: the values kept in the unit's files, written and read |
| `op1f_effects` | `effect:` | Level 8: the packs' effects in the unit's lists, which place plays which, their memory and their period |
| `op1f_lfos` | `lfo:` | Base 35: the packs' LFO layers in the unit's lists, which place rides which ([layers](layers.md#the-lines-the-base-writes)) |
| `op1f_engines` | `engine:` | Level 9: the packs' engines in the unit's list, which sound plays which, their memory, their period, their sounds and the unit's count of user sounds |
| `op1f_sample` | `sample:` | Base 39: each drop a pack asked for, its end with the frames put in, a refusal and why, and the count of the unit's own drops into its sampler ([your engine's sample](sample.md#the-lines-the-base-writes)) |
| `op1f_sample_restore` | `sample:` | Base 39: after a start, each cut put back into a sound that plays a pack's engine, or why not |
| `op1f_drum` | `drum:` | Base 43: the drum engines in the drum's engine list, which drum sound rides which, and when a ride ends ([a drum engine](drum-engine.md#the-lines-the-base-writes)) |
| `op1f_tape_art` | `artwork` | A picture put together on the unit, and from what |
| | `aud` | Every sixteenth second: the share of the processor the audio thread took, the longest block, and the blocks a second |
| | `os heap:` | Every sixteenth second: how much of the firmware's own heap is free at its top, and the least it has been |
| | `frame cost:` | When another screen is shown, and now and then: what a frame costs, split into the firmware's work before the draw, the firmware's draw and our own frame work |

Sample log output from a unit running the first three examples:

```
cards: 3 card(s) from the loader, 3 in use, 0 not used, 0 more than the list holds
cards: 'list' version 1, level 3: a frame call yes, 1 picture(s), a choice among them no, an input function yes
artwork list.svg: put together on the unit, 1694 bytes: 378 from 1 of the unit's own picture(s) and 1316 from user/pk/list.pack, in 2706450 cycles
page: 'list' opened in mode 4, its document at 0x8cb5b0c8 under screen 77, the train's
text: 'list' made a text of the part list_title of its picture
page: 'list' closed: the pack closed it; 1 opened since the start
input: 'list' took 3 down, 3 up, 0 turns since the start
```

A pack that overloads the audio thread shows up in `aud`, and slow UI code shows up in `frame cost:`. `module/build_q_quiet.h` provides a small rate-limiting helper so periodic diagnostic logs emit immediately when values change and stay quiet when idle (used by the examples).

## The four packs of open-field-packs

`8 tracks`, `fx train`, `lfo`, and `sidechain` are standard card-based packs hosted in a separate repository, [open-field-packs](https://github.com/LaP0573/open-field-packs), and serve as full-scale reference implementations of the base API. They rely on the same public interfaces available to any pack: frame callbacks, recipe-built SVGs, pack folders (`fx` for `fx train` presets, `lfo` for `lfo` presets), level 7 persistence in tape and sound files, and mode-scoped pages. From v12 onward, `lfo` registers as an LFO layer (`ufo` in the stock LFO list for synth and drum sounds, [layers](layers.md)). From v18 onward, `fx train` registers as an effect layer (`train` in the stock effect lists for synth and drum sounds) and exposes every level 8 pack effect on its wagons via the shared effect registry. The base has no special-case code for any of them. Anything not yet covered by the base API is handled through each pack's own patch table generated from its `profile.json`.

## What the base does not offer yet

- **Audio stages before an instrument's effect, or per tape track.** Level 6 provides three tap points: post-effect on an instrument, and pre-/post-effect on the master bus.
- **Multi-pack drum engines.** Level 9 engines target synth sounds only (base 43 adds a single-pack drum engine interface via `op1f_drum_engine_1`).
- **More than four knobs on an effect, or eight on a synth engine.** Extra parameters must be persisted via level 7 and edited on a custom page.
- **Subdirectories in USB disk mode.** A pack can create subdirectories on disk, but USB disk mode hides them and `op1f_list` skips them.
- **File writes from an input callback.** Always rejected (`OP1F_NOT_NOW`); defer writes to the frame callback.
- **Global settings inside the firmware's own settings file.** Starting in base 32, pack settings appear in the system settings menu and are persisted by the base in its own settings file ([level 6](level-6.md#settings-base-32)); anything else goes in a pack's level 3 folder.
- **Direct firmware patching through the card.** Packs that must hook stock firmware code directly carry a patch table, as shown in `examples/trampolines/` ([a first pack](first-pack.md), "A pack that changes the firmware"). Two packs cannot patch the same address: the later pack by filename is skipped, and if `base.pack` is skipped, every pack depending on the base is skipped too ([level 6](level-6.md), "Two packs at one place of the firmware").

Extending the base to add a missing capability requires a base change ([below](#a-change-to-the-base)). Open an issue before starting work ([CONTRIBUTING.md](../CONTRIBUTING.md)).

## A change to the base

Because the base is a pack, changing it produces a new `base.pack` from `packs/base.json` and its source files, which is copied onto the unit without reinstalling firmware.

1. **Sources.** `packs/base.json` lists modular source units for cards, pages, input, folders/files, text/canvas painting, sequencers, notes, audio stages, memory, persisted values, effects, and engines. Public API declarations live in `module/build_r6e_card.h`.
2. **Adding capabilities.** Preserve every existing struct field, `asks` kind, and symbol semantics so packs built for older bases continue working unchanged. New levels add a header and a new mark (e.g. `op1f_level_11`); post-level-10 extensions keep the 64-byte card and add a dedicated mark.
3. **Version and release fields in `packs/base.json`.** Leave `version` and `release` untouched in feature PRs—the maintainer bumps them during the base release step after merge ([building](build.md#a-change-to-the-base-and-its-release)). Only bump `interface` if an exported symbol changes semantics, in which case dependent packs must also be rebuilt against the new interface number.
4. **Build output.** `build_all.py` will report `ahead` for `base.pack`, which is expected when sources are ahead of the last release. Do not modify `builder/base.pack`, `builder/base-pack.json`, `catalog/packs/base.json`, or the `base.pack` entry in `packs/built.json`; PR checks reject changes to release artifacts.
5. **Hardware testing.** Copy `out/packs/base.pack` onto the unit over the existing file, reboot, and verify the log.

Changes to the base that also require new loader functionality are much rarer and require a loader update and firmware reinstall ([building](build.md), "A change to the loader"). In that case the base imports the new loader's capability mark so older loaders cleanly skip it and log the missing mark.
