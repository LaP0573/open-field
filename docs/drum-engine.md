# Drum engines (base 43)

At [level 9](level-9.md), a pack adds a synth engine that rides the stock `dsynth`. From base 43 onward, a pack can also add an entry to the **drum** engine list (Shift+T1 in drum mode, alongside the stock drum sampler and `dbox`). A drum engine rides the stock **drum sampler** and produces no audio of its own: underneath, the drum sampler runs normally with its kit, sample buffer, and slice points, and the firmware saves and loads the kit as usual. Your pack provides the engine name in the list and in saved sound files, plus a custom T1 page that receives key and knob events first. This fits packs that edit or manipulate drum kits — for example, slicing a kit's sample across keys.

This is not a level. The level stays 10. Base 43 adds one kind of ask, `OP1F_ASK_DRUM_ENGINE` (12), on a card of level 8 or later, and a mark, `op1f_drum_engine_1` ([below](#the-mark)). From base 47 the base takes up to 128 drum engines of all packs together ([below](#the-ask)); before, one.

The API declarations are in `module/build_r6e_card.h`, under "Base 43: a drum engine". If this document and the header disagree, the header is authoritative.

## What the owner meets

- **Drum engine list** (Shift+T1 in drum mode): displays your engine's name alongside the stock engines. Because the firmware sorts the list alphabetically (just like the synth list), your engine appears in alphabetical order rather than at the end. Its entry has no preset list underneath it.
- **Selected on a drum sound playing the drum sampler**: the sound remains unchanged (same kit, same slice points) and T1 displays your page. Until your frame callback registers a document with `op1f_page_stand_in(card, ask, document)`, the base shows a blank stand-in page with your ask name for direct painting (document pointer `0`), just like a synth engine page.
- **Selected on a drum sound playing `dbox`**: nothing changes and the base logs a message. Switch that slot to the drum sampler (any kit) first, then select your engine.
- **Keys and knobs**: delivered to your input callback first, as on any custom page (all four encoders, Shift, and the keyboard). Events your callback does not consume pass through to the stock drum sampler page: keys trigger slices and encoders adjust the stock parameters.
- **Other screens** (T2–T4, Shift+T1, or another mode): hide your page like any stand-in page, and pressing T1 brings it back immediately.
- **Automatic kit load on list close**: on hardware, closing the engine list triggers a drum sampler kit load roughly 0.1–1 s after selection. Any kit loaded or selected on that slot within about 2.5 s of picking your engine preserves the ride; after that window, loading or selecting a kit ends it.
- **Ending the ride**: ends when the user selects the drum sampler (one of its kits) or `dbox` from the list on that slot, or loads a sound that does not name your engine. T1 returns to the stock page.
- **Saved files**: the sound file records your engine name in the base's `op1f_engine` field, just like a synth sound riding a pack engine ([level 9](level-9.md)). Reloading the file restores the ride. Without your pack — or on stock firmware — the same file loads as the drum sampler with its kit and slice points intact, because all stock fields remain untouched.
- **`shown(where, how)`**: notified when your page enters or leaves the screen. `where` is the drum slot (`OP1F_PLACE_DRUM + slot`, `8`–`15`); `how` is `OP1F_SHOWN_UP` when shown and `0` when hidden.

Each of the eight drum sounds rides one engine or none. Picking it on one drum sound changes no other. Picking another pack's drum engine on a sound that rides one moves the ride, and T1 shows that engine's page.

MIDI's drum engine pick (CC 111) carries 7 bits, so it reaches entries up to 127 only; the list reaches all.

## The ask

```cpp
static const Op1fDrumEngine chop_engine = {{sizeof(Op1fDrumEngine), "chop", 0, chop_shown}};
static const Op1fAsk asks[] = {{OP1F_ASK_DRUM_ENGINE, &chop_engine, sizeof chop_engine}};
```

In a recipe, declare the ask as `{"kind": "drum engine", "name": "chop", "shown": "chop_shown"}` (`shown` may be `null`); `tools/pack_build.py card` generates the descriptor table and marker reference automatically.

The descriptor is level 5's 28-byte header: `name` must be 1–15 characters from `a`–`z`, `0`–`9`, space, `-`, and `_`, excluding reserved stock names (`dbox`, `drum`, `drums`, `sampler`, `drum sampler`, `drum_sampler`, `synth`) and any name already present in the drum list; `flags` is `0`; `shown` is your callback or `0`. It references no firmware addresses.

**Up to 128 of them.** From base 47 the base takes up to 128 drum engines of all packs together (before, one). Each is its own row of the drum's engine list, entries 32 to 159. The order is the packs by file name, then each card's asks in order. The first 128 are taken; the others are left aside, and those packs run without them. The log says so: a line each for the first 16 left aside, then one line that counts the rest ([below](#the-lines-the-base-writes)).

A card may ask for several drum engines, each with its own name. Two of one name on one card: the pack tool refuses it. A name the list already shows (the unit's own, or an earlier pack's drum engine) is left aside with a line. Ask for a drum engine only if your pack needs it.

## Beside the other pages

The drum engine page shares the base's engine screen-table entry with synth engine pages: because synth engines belong to synth mode and drum engines belong to drum mode, the two never conflict. Full-mode overlays (pages opened with `op1f_page_open` or sequencer stand-in pages) sit above it just as over any single-screen stand-in page. Pack drum effect pages (T3) and drum LFO pages (T4) occupy separate screen entries and coexist independently.

## The mark

A pack with a drum engine ask references `op1f_drum_engine_1` (constant `1`) so bases earlier than 43 skip loading it. On an earlier base, a pack that omits the marker symbol loads with the unrecognized ask skipped and logged.

## The lines the base writes

| Line | Meaning |
| --- | --- |
| `drum: '<name>' of '<pack>' rides the drum sampler, entry <n> of the drum's engine list` | Your engine is in the list, once a start; one line each for the first 16 engines |
| `drum: <k> more ride the drum sampler, entries <a> to <b> of the drum's engine list, from '<x>' to '<y>': not said one by one` | The other engines in the list |
| `drum: the drum engine of '<pack>' (its ask <n>) is left aside: <why>` | Your engine is not in the list: its name is one the list shows or cannot show, the base takes 128 drum engines of packs already, or the unit's catalog has no list of drum engines or no row for `dbox`; one line each for the first 16 |
| `drum: <k> more drum engine ask(s) left aside, not said` | The other asks left aside |
| `drum: '<name>' picked on drum <n>, which plays another engine: pick the drum sampler there first` | Picked on a drum sound that plays `dbox`; nothing changed |
| `drum: drum <n> rides '<name>'` | That drum sound rides your engine now (picked, or loaded from a file that names it) |
| `drum: drum <n> plays the drum sampler's own page again` | The ride on that drum sound ended |
| `drum: drum <n> keeps '<name>' over the kit loaded just after the pick` | The list loaded a kit of the drum sampler as it closed (within about 2.5 s of your pick); the ride stays, and your engine's name goes into that kit's sound |
| `cards: '<pack>' asks for a drum engine (its ask <n>) that is left aside: its table is not a head` | The ask points at nothing, or at fewer than 28 bytes |
| `page: '<pack>' stands in for the drum engine's page of drum <n>, its document at 0x...` | Your page went up |

The `drum:` lines originate from `../src/main/op1f_drum.cpp` in the log. The four pick/ride messages (picked on another engine, rides, plays the drum sampler's own page again, and keeps over the kit) are rate-limited to 32 log lines combined per boot.

## A lifted cut dropped into the drum sound

Your engine can drop lifted tape audio into the drum sound it rides using the base's [sample helpers](sample.md): call `op1f_sample_drop(card, ask, OP1F_PLACE_DRUM + slot)` from your input callback (typically key 11, Drop, on your page), then poll `done` with `op1f_sample_get` in your frame callback. The firmware runs the stock drum sampler page's asynchronous drop job. This patches one additional firmware site — the entry point of the drum drop job (`0x8f00ba38`, [the change list](changes.md)) — while drops not requested by a pack proceed unchanged.

## A sample your pack wrote itself

If your pack writes directly into a drum sound's sample buffer (for example, `veffchop` pasting a copied slice's audio after the kit's sample data), call `op1f_sample_changed(card, ask, OP1F_PLACE_DRUM + slot)` to tell the firmware to persist the modified buffer. Like a drop, this may only be called from your input callback on an `OP1F_KEY_THREAD` event — a pack that writes the buffer in its frame callback calls it on the next eligible input event on its page; calling from anywhere else returns `OP1F_NOT_NOW` without queuing anything. When the job executes asynchronously, the base marks the drum sound modified (just as the stock drum drop does after importing), so the firmware saves the sample buffer as it does for a dropped clip. Returns a positive ticket (poll `done` with `op1f_sample_get`; `answer` is `0` once marked) or an error code (`OP1F_NOT_NOW`, `OP1F_BAD_NAME`, `OP1F_NOT_HERE`, `OP1F_BUSY`, or `OP1F_FAILED`), matching `op1f_sample_drop`. Logs `sample: mark <t> into drum <n> for '<name>': queued` and `sample: mark <t>: drum <n> marked changed after <k> frame(s): the unit keeps its sample`.

## What the base reads and changes of the firmware

Two firmware sites are patched: the entry point of the drum engine selection function called by the drum engine list and MIDI with the selected engine ID and drum slot ([the change list](changes.md), `0x8d4eb160`), and the entry point of the drum drop job ([above](#a-lifted-cut-dropped-into-the-drum-sound)). Selecting your engine on a slot playing the drum sampler is intercepted completely — the firmware's selection function is skipped and the sound remains unchanged. Every other selection passes through to the firmware after the base ends any active ride (unless a kit is selected on that slot within ~2.5 s of picking your engine, which keeps the ride as noted above).

The base inserts your engine's entry into `drum_types` when reading the catalog (just as level 9 inserts synth engines into `synth_types`) and strips it when writing the catalog back. The `op1f_engine` field on drum sounds is handled by the base's values unit, which already reads and writes base metadata fields in drum sound files. The base also reads the currently selected drum slot, each drum slot's active engine type, and — once — the firmware function that maps a drum engine type to its screen ([the firmware's functions](firmware-interfaces.md)).
