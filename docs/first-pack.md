# Writing your first pack

This walkthrough covers building a minimal pack (`wink`, in `examples/wink/`), inspecting its structure, installing it on an OP-1 Field, reading its log output, and modifying it.

`wink` adds a blinking red dot to the tempo screen. It does not patch stock firmware or reference any firmware addresses—it interacts exclusively with the shared `base.pack` API ([docs/base.md](base.md)). This card-based pattern is the recommended model for new packs.

Steps 1 and 2 require only the build toolchain ([docs/build.md](build.md)). Steps 3–5 require an OP-1 Field running OS 1.7.3 with open-field and `base.pack` installed ([docs/guide.md](guide.md)).

Read [NOTICE.md](../NOTICE.md) first: packs execute native code inside the firmware, and a buggy pack can prevent normal startup until removed (step 3 explains safe boot recovery).

## 1. Build it

From the repository root:

```bash
python -I tools/build_all.py
```

This builds all packs and examples into `out/` and verifies each file's size and SHA-256 against `packs/built.json`. The compiled example is `out/examples/wink.pack` (2,130 bytes).

`build_all.py` refuses to overwrite existing output, so delete `out/` before rebuilding or specify another directory with `--out`.

To build `wink` standalone (also refuses to overwrite an existing output file):

```bash
python -I tools/pack_build.py build3 --recipe examples/wink/recipe.json --profile profiles/op1f-1.7.3.json --out out/wink.pack
```

The profile is only used to embed the target firmware's 4-byte SHA-256 prefix in the pack header; `wink` itself patches nothing in firmware.

To inspect a built pack file:

```bash
python -I tools/pack_build.py check --pack out/examples/wink.pack
```

This prints header fields, exported/imported symbols, card metadata, and embedded artwork entries. See [docs/packs.md](packs.md) for field definitions.

## 2. What it is made of

`examples/wink/` contains six files:

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack metadata: name, version, source files, artwork entries, and card configuration. |
| `wink.cpp` | Pack C++ code containing the per-frame callback. |
| `wink_card.s` | Generated card definition (**do not edit by hand**; generated with `tools/pack_build.py card`). |
| `wink_pictures.s` | Generated artwork directory (**do not edit by hand**; generated with `tools/pack_build.py pictures`). |
| `tempo.svg.make` | Declarative artwork patch instructions applied to the device's stock `tempo.svg` at runtime. |
| `README.md` | Brief overview of the example. |

**The card.** Card-based packs declare what they need from the base in a `card` block in `recipe.json`:

```json
"card": { "level": 1, "frame": "wink_frame", "pick": null, "pictures": true }
```

This requests base level 1 (per-frame callbacks and artwork serving), registers `wink_frame` as the frame callback, and enables serving the pack's artwork. The generated `wink_card.s` automatically imports the `op1f_level_1` capability symbol—if `base.pack` is missing or too old to export it, the loader skips `wink` and logs the reason.

**Artwork.** The tempo screen loads `tempo.svg` from device assets. Because `wink` registers an artwork entry named `tempo.svg`, the base intercepts the load and supplies `wink`'s version instead. Rather than bundling Teenage Engineering's artwork, `tempo.svg.make` contains patch instructions telling the device to insert a red dot element (`id="wink_dot"`) just before the closing tag of its own stock `tempo.svg`. See [docs/base.md](base.md) ("Level 1: pictures") for supported instruction formats.

**The frame callback (`wink.cpp`).** The base invokes `wink_frame` once per frame on the display thread, passing an `Op1fFrame` struct with the active screen ID, millisecond clock, and display state:

```cpp
extern "C" void wink_frame(const Op1fFrame* now) OP1F_NAMED("wink_frame");
```

On first access, `wink_frame` looks up `wink_dot` in the tempo screen's SVG document and caches the handle. Whenever the tempo screen (ID 42) is active, it toggles the dot on for 500 ms and off for 500 ms. On all other screens, it returns immediately. It calls four base helpers resolved by the loader:

| Helper | Purpose |
| --- | --- |
| `op1f_screen(42)` | Returns the SVG document handle for the tempo screen. |
| `op1f_node(document, "wink_dot")` | Looks up the `wink_dot` node inside the document. |
| `op1f_show(dot, on)` | Shows or hides the node. |
| `op1f_log(...)` | Writes a formatted line to the device log. |

All base helpers, types, and thread rules are declared in `module/build_r6e_card.h`. `wink` includes the level-1 header, which exposes the level-1 subset.

**Log throttling.** `wink` uses `module/build_q_quiet.h` to rate-limit logging (logging on startup, dot transitions, and power popup events, and infrequently otherwise) so it doesn't flood the device log every frame.

## 3. Put it on your unit

1. Put your OP-1 Field into disk mode and open `packs/` (which already contains `base.pack`).
2. Copy `out/examples/wink.pack` into `packs/`.
3. Exit disk mode and reboot the device.

Alternatively (and required on macOS), connect on the install page's packs section, click **+**, pick `out/examples/wink.pack`, and send the update—the device prompts for T1 confirmation and reboots automatically.

The boot screen reads the same as before, `1.7.3 - open-field` and your base's release: packs are not listed there. Press the metronome button to open the tempo screen: a small red dot blinks near the top (0.5 s on, 0.5 s off).

If `base.pack` is missing, the boot screen counts `wink` as skipped and the log reports `nobody offers the name it needs, op1f_level_1`.

**Removing the pack:** delete `wink.pack` from `packs/` and reboot.

**Recovery if a pack breaks boot:** hold the **help** key while powering on until the boot screen appears. This activates safe boot—no packs load, the device boots into stock firmware, and disk mode still exposes `packs/` so you can delete the faulty file.

## 4. Read its lines in the log

The OP-1 Field records a log on every boot. To copy it (open-field 0.16 / base 34 and later):

1. Press **Shift + COM**, then **T4** to enter disk mode.
2. Open the `logs/` folder and copy the newest file (the current boot).
3. Exit disk mode.

On older bases without `logs/` in disk mode (before base 34):

1. Power off, then hold **COM** and power on to enter the bootloader menu.
2. Press `3` (developer menu), then `2` (drive mode). **Do not press `1`** (immediate factory reset).
3. Copy the newest file from `logs/` on the mounted drive.
4. Press `2` to exit drive mode and power off.

The log records loader actions, card registration, and artwork assembly. Example output (timestamps and log prefixes omitted):

```
loader: user/pk/wink.pack 'wink' version 1 is placed at 0x8d3ae554, 762656 from where it was linked: 38 places of its own moved
loader: 'wink' runs: 0 words, 0 in DDR code, 0 in L1 code written and read back, 0 already there, 0 left to another pack
loader: 'wink' is joined: 5 names of other packs in 6 places, 0 optional names nobody offers; its sum as linked 7c44f9f4
cards: 'wink' version 1, level 1: a frame call yes, 1 picture(s), a choice among them no, an input function no
artwork tempo.svg: made on the unit, 44094 bytes: 43996 of the unit's own picture and 98 from user/pk/wink.pack, in 2167384 cycles
```

`0 in DDR code` confirms `wink` patches zero firmware addresses; `5 names of other packs` accounts for `op1f_level_1` and the four base helpers; the `artwork` line shows `tempo.svg` built on-device from the stock SVG plus 98 bytes from `wink.pack`.

Further down, `wink`'s own log output appears (tagged `wink` from the filename argument passed to `op1f_log`):

```
  85.542.107: I wink[1]: wink: dot found in tempo.svg; looked for 1 times; on 2 times in 256 frames, 2 in all; after 11 periods held (activity); 4 printed, 11 held
```

Every 256 frames, the base also logs callback timing statistics (in microseconds):

```
cards: 'wink' frame call: 256 calls, 2216 us in all, 1 least, 585 most
```

Load addresses vary depending on which other `.pack` files are installed, as packs are placed contiguously in alphabetical filename order ([docs/packs.md](packs.md), "Reading the placed code"). Any `is left out` line explains why a pack failed to load; see [docs/packs.md](packs.md) for all loader diagnostics.

## 5. Change it

Open `examples/wink/wink.cpp`, change `HALF_A_SECOND = 500` to `HALF_A_SECOND = 250` to double the blink rate, and bump `"version"` to `2` in `examples/wink/recipe.json`.

Because both the generated card and artwork directory embed the pack version, regenerate them from the recipe:

```bash
python -I tools/pack_build.py card --recipe examples/wink/recipe.json --out examples/wink/wink_card.s
```

```bash
python -I tools/pack_build.py pictures --recipe examples/wink/recipe.json --out examples/wink/wink_pictures.s
```

The build validates both generated files against the recipe and aborts if they are out of sync. Rebuild into a new directory:

```bash
python -I tools/build_all.py --out out-changed
```

`build_all.py` prints `DIFFERS` for `examples/wink.pack` and exits with status 1 because the binary changed. To record the new size and SHA-256 in `packs/built.json`:

```bash
python -I tools/build_all.py --out out-kept --update
```

Copy the rebuilt `wink.pack` onto your unit and reboot. The dot blinks twice as fast and the log reports `'wink' version 2`.

Revert your test edits when finished (`git checkout examples packs/built.json`) unless you intend to commit them.

## 6. A pack of your own

Copy `examples/wink/` to a new folder and rename the pack across its files:
- In `recipe.json`: update `name`, `build`, source/artwork paths, and the `card.frame` function name.
- In the C++ file: rename the callback function and log tag.
- Regenerate `*_card.s` and `*_pictures.s` from your recipe (step 5) and build with `pack_build.py build3` (step 1).

Base capabilities are organized into progressive levels, each with example packs:

| Level | Capabilities | Example(s) |
| --- | --- | --- |
| 1 | Per-frame callback, artwork patching/serving, SVG node helpers, logging | `wink` |
| 2 | Custom UI page with key and encoder input | [`yoyo`](../examples/yoyo/README.md) |
| 3 | Device storage folders/files (optionally exposed in disk mode), page text | [`list`](../examples/list/README.md) |
| 4 | Direct framebuffer painting, stacked pages, text positioning/measurement, file deletion, key watching | [`sketch`](../examples/sketch/README.md) |
| 5 | Custom sequencer in the sequencer list, note monitoring | [`echo`](../examples/echo/README.md), [`duet`](../examples/duet/README.md) (with base 59's extra sounds) |
| 6 | Audio processing hooks, working memory allocation, named artwork overrides, settings | [`dub`](../examples/dub/README.md) |
| 7 | Persistent per-tape and per-patch metadata stored in device files | [`dub`](../examples/dub/README.md) |
| 8 | Custom audio effects in synth, drum, and master effect lists | [`crush`](../examples/crush/README.md), [`ping`](../examples/ping/README.md) |
| 9 | Custom synth engines in the synth list with bundled presets | [`pluck`](../examples/pluck/README.md), [`fold`](../examples/fold/README.md) |
| 10 | Live post-modulation parameter values for UI rendering | `crush`, `ping`, `pluck`, `fold` |

For larger production packs, study [open-field-packs](https://github.com/LaP0573/open-field-packs): `lfo` (level 4), `8 tracks` and `sidechain` (level 7), and `fx train` (level 8). It also shows how to structure a standalone pack repository whose `build.py` pulls tools and headers from a pinned commit of `open-field`.

See [docs/base.md](base.md) for levels 1–3, and the dedicated guides for [level 4](level-4.md), [level 5](level-5.md), [level 6](level-6.md), [level 7](level-7.md), [level 8](level-8.md), [level 9](level-9.md), and [level 10](level-10.md).

For custom artwork instructions, `tools/picture_make.py` tests building an SVG locally against a copy of your device's display assets, and `tools/picture_delta.py` computes delta-format artwork patches.

Before contributing changes, read [CONTRIBUTING.md](../CONTRIBUTING.md)—especially the rules against including firmware bytes or assets. To publish your pack on the install page, add a catalog entry ([docs/catalog.md](catalog.md)). Keep a `changes.json` in your repository that says what each version brings, and name it in your catalog entry: the install page shows it to everyone whose OP-1 has an older one, and you change it without a pull request here ([What's new](catalog.md#whats-new)). A `manual.md` beside it, named in the entry the same way, gives owners a manual on the install page ([A manual](catalog.md#a-manual)).

To let owners try your pack before it is stable, a new pack or your next version, list it as a beta ([A beta](catalog.md#a-beta)).

## 7. A pack that changes the firmware

Some features need hooks that the base API doesn't expose and must patch stock firmware directly (for example, [`8 tracks`](https://github.com/LaP0573/open-field-packs/tree/main/8%20tracks)). Direct-patching packs include a **patch table** mapping firmware addresses to pack routines. At boot, the loader verifies a CRC-32 checksum at each patch site before applying any write.

`examples/trampolines/` ([README](../examples/trampolines/README.md)) is the minimal template. It requires no base, hooks two startup functions, increments a counter, and writes one log line.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, and source list. |
| `profile.json` | Patched firmware sites (address, length, CRC-32 checksum) and patch table entries. |
| `trampolines_table.s` | Generated patch table (**do not edit by hand**; generated with `tools/table_build.py`). |
| `trampolines.s` | Blackfin assembly hook stubs and trampoline slots. |
| `trampolines.cpp` | C++ helper that logs the call count. |

Build standalone with its profile:

```bash
python -I tools/pack_build.py build3 --recipe examples/trampolines/recipe.json --profile examples/trampolines/profile.json --out out/trampolines.pack
```

**Patched sites.** Both target the first instruction of stock functions called once during boot:
- `0x8c0dd488`: draws text using the firmware font (called for the boot screen version string).
- `0x8c053a9c`: a single-argument function called immediately afterward.

At each site, the loader overwrites the entry instructions with a jump to the pack's hook stub.

**Trampolines.** Because the jump overwrites original instructions that the function still needs, the loader copies those original instructions from live firmware memory into a reserved **trampoline buffer** ("room") inside the pack and appends a jump back to the continuation address. Each hook stub finishes by jumping to its trampoline buffer—executing the original instructions and resuming the stock function cleanly without ever shipping firmware bytes in the pack.

**Assembly stubs (`trampolines.s`).** The first stub increments a counter and jumps to its trampoline. The second saves two registers, calls the C++ function, restores the registers, and jumps to its trampoline. Its comments explain register preservation and the Blackfin 12-byte stack argument space rule; see [docs/methods.md](methods.md) for ABI details.

**Calling stock functions (`trampolines.cpp`).** Card-based packs use `op1f_log`, whereas standalone packs bind stock firmware addresses directly via typed function pointers:

```cpp
typedef void (*LogFn)(int level, const char* file, int line, const char* format, ...);
#define STOCK_LOG ((LogFn)0x8c053a20u)
```

See [docs/firmware-interfaces.md](firmware-interfaces.md) for known firmware function signatures.

**Profile (`profile.json`).** Lists each patch site under `patches` (with its CRC-32 checksum) and defines the patch table under `tables` (kind `jump`, target symbol, trampoline `room` symbol, and `copies` byte count). Because the second trampoline copies 12 bytes—more than the 8-byte jump footprint—its table entry includes a dedicated checksum covering all 12 bytes.

**Example log output** (captured on OS 1.7.0; `trampolines` has not yet been run on OS 1.7.3 hardware):

```
   1.089.800: I trampolines[1]: trampolines: the draw of the version text came through its trampoline 1 time(s), and this is call 1 through the second; the rooms' sums are 6dc09fde and 096568b4
```

The reported checksums hash the filled trampoline buffers (these values differ on OS 1.7.3 because return addresses differ).

**Creating your own direct-patching pack:** copy `examples/trampolines/` and rename identifiers in `recipe.json` (`name`, `build`, `sources`) and `profile.json` (`id`, `group`, `part`, `file`). Then:

1. **Locate target addresses** in your own firmware dump using [docs/methods.md](methods.md).
2. **Compute site checksums and trampoline copy lengths**:

```bash
python -I tools/place_sum.py --stock <your os.ldr> 0x8c0dd488 0x8c053a9c
```

3. **Populate `profile.json`** with plain-English descriptions of each site and hook, then generate the patch table:

```bash
python -I tools/table_build.py --profile examples/trampolines/profile.json --all
```

4. **Write your stubs and C++ code**, and validate assembly call frames with `stub_calls.py`:

```bash
python -I tools/stub_calls.py --listing build/example_trampolines_placed.dis.txt --all examples/trampolines/trampolines.s
```

   (Generate the disassembly listing using the `placed` command in [docs/packs.md](packs.md), "Reading the placed code".)
5. **Build, copy to `packs/`, reboot, and inspect the log.** Keep safe boot (**help** key) in mind while iterating.

A pack can combine both a base card and direct firmware patches. Two packs cannot patch the same firmware address—the loader skips the later pack ([docs/packs.md](packs.md)).
