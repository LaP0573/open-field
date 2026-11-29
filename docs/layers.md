# Layers: a row of your own over the unit's own effect or LFO (bases 35, 37 and 47)

A [level 8](level-8.md) effect attaches to a stock effect and replaces it: wherever the pack effect is active, the stock effect is bypassed. A **layer** does not replace anything. It adds a custom entry to one of the stock lists, and when a slot rides it, the underlying stock effect or LFO remains active and runs as usual — regardless of what the user, another pack, or MIDI selects underneath. Your pack's behavior runs on top.

- **Base 35** adds layers: an effect may be a layer, in the unit's lists of effects, and a new kind of ask, `lfo`, is a layer of a sound's list of LFOs. Three helpers start and end a ride and choose the page.
- **Base 37** lets drum sounds ride an LFO layer too.
- **Base 47** lets an LFO layer carry a **wave**: a function of yours the base calls once a block, which moves an effect's knob values and a pack engine's values for that block ([below](#an-lfo-layers-wave-base-47)).

None of them is a level. The level stays 10, and a card with a layer names the mark `op1f_layer_1`, so the loader leaves it out under a base before 35.

For complete real-world examples, see [open-field-packs](https://github.com/LaP0573/open-field-packs): `lfo` (from version 12) is an LFO layer whose `ufo` entry in every synth and drum sound's LFO list drives four custom LFOs; `fx train` (from version 18) is an effect layer with no `process` callback whose `train` entry in every synth and drum sound's effect list manages four effect slots rendered by the pack itself, with T3 showing its custom page.

The API declarations are in `module/build_r6e_card.h`, under "Base 35: layers". If this document and the header disagree, the header is authoritative.

## What the owner meets

Suppose your pack defines an effect layer named `halo`. On a sound slot or the master bus:

- **The list.** Shift+T3 opens the effect list (or the master effect list from the mixer). `halo` appears alongside stock and pack effects for every synth sound, every drum sound, and the master bus. While a slot rides `halo`, opening the list places the cursor on `halo`.
- **Selection.** Because the stock list activates entries as you scroll, navigating to `halo` steps through intermediate rows and selects each one temporarily. When the cursor stops on `halo`, the slot begins riding it, and the base restores the underlying stock effect that was active when the list opened (its type, knob values, and on/off state). Scrolling off the row ends the ride; returning to it starts the ride again over that same underlying effect.
- **Audio.** The underlying stock effect runs normally: its key toggles it on/off, the knobs control its parameters, and stock LFOs modulate it. Your `process` callback then runs once per audio block wherever the slot plays.
- **Changing the underlying effect.** While riding a layer, the underlying stock effect can still be changed via its own page, another pack, or MIDI. The ride continues over the new effect.
- **Ending the ride.** A ride ends when another row in the list is selected, when a preset without the layer (or with a different one) is loaded into the slot, or when your pack calls `op1f_layer_end`.
- **Saved files.** The underlying stock effect is saved as the user left it, including its on/off state (never forced off). The base writes the layer name to the `op1f_effect` field in the sound file. The master bus's active ride is saved in the base's store.
- **Page.** T3 displays the underlying stock effect's page as if no layer were active, until your pack switches to its custom page via `op1f_layer_page` (see below).

An LFO layer behaves identically in a sound's LFO list: Shift+T4 opens the list, T4 opens the page, the underlying stock LFO (type, parameters, and on/off state) is preserved from when the list opened, and the saved sound stores the layer name in `op1f_lfo` alongside `op1f_effect` and `op1f_engine`.

**Without your pack** (on bases before 35, or on stock firmware), the sound plays its underlying stock effect or LFO as saved. Under open-field when the pack is missing, the base logs a warning once per boot (see below). When the pack is reinstalled, any sound still naming the layer rides it again.

## For every ride, from base 35 on

Starting in base 35, opening the effect list (Shift+T3, including on the mixer) places the cursor on the active pack effect's row. Earlier bases opened the list on the underlying stock effect instead. This applies automatically to level 8 effects as well, with no pack changes required.

## An effect that is a layer

Declare an `effect` ask with `"layer": true`:

```json
"asks": [
  { "kind": "effect", "name": "halo", "layer": true, "process": "halo_process", "cycles": 30000,
    "reset": null, "shown": "halo_shown" }
]
```

This generates level 8's `Op1fEffect` descriptor with the `OP1F_EFFECT_LAYER` flag set in its header:

| Recipe field | Layer behavior |
| --- | --- |
| `name` | Same rules as level 8: 1–15 characters from `a`–`z`, `0`–`9`, space, `-`, and `_`; must not match any of the 11 stock effects, any stock LFO, or any pack LFO layer |
| `rides` | Omit — a layer does not replace a specific stock effect |
| `params` | Omit — layers have no parameters of their own. The knobs control the underlying stock effect, so `op1f_param_get`, `op1f_param_set`, and `op1f_param_heard` return `OP1F_BAD_NAME` for a layer, and LFO pages list the stock effect's knobs |
| `process` | Callback function or `null`. When `null`, the layer still provides a list entry, ride state, saved metadata field, and page, while any audio work is done elsewhere in your pack (such as a [level 6](level-6.md) stage or an effect run via `op1f_rack_run`) |
| `cycles` | `0` or omitted when `process` is `null`; otherwise same as level 8 |
| `reset`, `state_bytes`, `state_align`, `shown` | Same as level 8 |
| `mono` | Same as level 8. `tails` has no effect on a layer; `process` is called on every audio block where the slot plays |

**What `process` receives.** Level 8's `Op1fEffectBlock`, with the following field meanings:

- `on` is `1` when the underlying stock effect ran in this block (enabled), or `0` when it was bypassed. Your `process` callback runs after the stock effect when enabled, and in its place in the signal path when bypassed.
- `values` is `0` (null).
- `fresh` is `1` on the first call after a ride begins (list selection, preset load, `op1f_layer_start`, or boot) and after the underlying stock effect is recreated (switching stock effects or loading another sound).

`op1f_riding` and `op1f_rack_at` work for layers just as for standard effects. `op1f_rack_ready` returns `OP1F_BAD_NAME`, because a layer only runs over a stock slot.

A base earlier than 35 skips an effect with `OP1F_EFFECT_LAYER` as an invalid descriptor and loads the rest of the card. However, a card with a layer references `op1f_layer_1`, so the loader rejects it before reaching that stage.

## An LFO layer

Declare an `lfo` ask on a card of level 8 or later:

```json
"asks": [ { "kind": "lfo", "name": "ufo", "drum": true, "shown": "lfo_ufo_shown" } ]
```

| Recipe field | Table field | Meaning |
| --- | --- | --- |
| `name` | `head.name` | Display name in the LFO list. 1–15 characters from `a`–`z`, `0`–`9`, space, `-`, and `_`. Must not match any stock LFO (`tremolo`, `value`, `random`, `element`, `midi`, `velocity`) or an LFO layer registered by an earlier pack. Effect and LFO lists are separate, but the pack builder rejects reusing the same name for an effect and an LFO layer on the same card |
| `drum` | `head.flags` | `OP1F_LFO_DRUM`: allows drum sounds to ride this LFO layer as well (see below) |
| `shown` | `head.shown` | Called when your custom page enters or leaves the screen. May be `null` |

The table is `Op1fLfo`, the head alone: 28 bytes. Such an LFO layer has **no function on the audio thread**, except its wave from base 47 (next section). A pack that moves the sound without a wave does it through level 6's stages, or as `lfo` does, through its own table of changes.

**The firmware never sees the layer name.** No selection, saved file, or firmware-written list ever contains the LFO layer's name. Saved sounds always retain their underlying stock LFO, while the base's `op1f_lfo` field records the layer.

**Valid slots.** Synth slots `0`–`7`. With `OP1F_LFO_DRUM`, also drum slots `OP1F_PLACE_DRUM` + slot (`8`–`15`) starting in base 37. Never the master bus, which has no LFO.

**Drum sounds and `OP1F_LFO_DRUM`.** The entry appears in the drum LFO list regardless of the flag, because the firmware populates synth and drum LFO lists from the same table. Without the flag — or on bases 35 and 36 — selecting it on a drum sound starts no ride and passes nothing to the firmware, leaving the drum sound's LFO wherever the cursor previously left it. Bases 35 and 36 accept the flag but restrict rides to synth sounds.

**`shown(where, how)`** follows the same contract as an effect's `shown` callback ([level 8](level-8.md), "The page on T3"): `where` is the slot (`0`–`15`), `how` is `OP1F_SHOWN_UP` (OR'd with `OP1F_SHOWN_OFF` while the underlying stock LFO is disabled), and `0` when your page leaves the screen. It is not called while the stock LFO page is shown.

`op1f_riding(card, ask)` returns a bitmask with bit `n` set for slot `n`, just as for effects. Parameter helpers return `OP1F_BAD_NAME`.

**Up to 8 LFO layers** are supported across all loaded packs combined (`OP1F_LFOS_MOST`). Excess or invalid asks are skipped with a log message while the rest of the card loads.

## An LFO layer's wave (base 47)

An LFO layer may carry a **wave**: a function of yours, which the base calls on the audio thread once a block. The block is 64 frames, about 1.45 ms. The wave may move the four knob values of the place's effect and the eight values of a pack's engine, for that block only. The knob stays where it is: the base writes no stored word, and the saved sound is as the owner left it.

```json
"asks": [ { "kind": "lfo", "name": "sway", "drum": true, "shown": null, "wave": "sway_wave", "cycles": 3000 } ]
```

`wave` and `cycles` come together or not at all. `wave` is a function of your pack, on an even address. `cycles` is the most one call takes, 1 to 8,000. The table is `Op1fLfoWave`, 36 bytes: the head, then `wave` at +28 and `cycles` at +32. Without them the table is 28 bytes, an LFO layer as before. The base reads the part it knows: a table of 36 bytes or more whose `wave` is not 0 carries a wave, and any other table of 28 or more is a plain layer, as on base 46.

```cpp
void sway_wave(Op1fWaveBlock* now);
```

**The block** is `Op1fWaveBlock`, 184 bytes at base 47 (read `bytes`: a later base may hand more). It lives for the call only: read it and write its values inside the call, and keep no pointer to it.

| Word | What it says |
| --- | --- |
| `place` | 0 to 7 a synth sound's slot, 8 to 15 a drum sound's |
| `frames` | The block's frames, 64 |
| `period` | A 96th of a beat, in samples times 2^18, as an effect's block has it |
| `playing` | 1 while the tape plays |
| `fresh` | 1 at the first call after a ride began (a pick, a load, `op1f_layer_start`, a start), and when the call before at this place was not in the instrument's block just before |
| `blocks` | The instrument's blocks since the start. The synth and the drum count their own |
| `on` | 1 when the place's effect is switched on |
| `effect_count`, `effect_values`, `effect_low`, `effect_high` | The effect's values, in and out, with their ranges. Up to 4 |
| `engine_count`, `engine_values`, `engine_low`, `engine_high` | A pack engine's values, in and out, with their ranges. Up to 8 |

A value beyond its count is not read. The base holds every written value to its range.

**The call.** Once a block, for every place that rides the layer and whose sound the instrument's block plays now: a synth sound's slot, a drum sound's with `OP1F_LFO_DRUM`, never the master. It comes before the place's effect plays that block, and it comes whether the effect is switched on or not (`on` says which). It does not come for a place that does not ride the layer, nor while another sound plays, nor while the wave is switched off for its cost.

**What it moves.**

- For a pack's effect that the place rides, `effect_values` are the pack's own numbers and `effect_low`, `effect_high` its ranges.
- For the unit's own effect (alone, or under an effect layer), each value is the upper half of the knob's word and the range is that knob's row. `effect_count` is 0 for a block where the base cannot reach the knobs: the effect played already, or the rows of its type are not in order. When the effect is on and its object was made before the base knew of the waves, for a second of the sound's blocks in a row, the log says so once (below).
- For a pack's engine on a synth sound's slot, the eight values in the engine's numbers.
- **Never the unit's own engines, nor the envelope, nor a drum sound's engine:** `engine_count` is 0 there. A pack's drum engine (base 43) is a drum sound's engine too.
- **Never the wagons a pack runs itself.** With `fx train`, only the wagon under the lamp is moved. The other wagons stay as they are: the wave never reaches them. They run on `fx train`'s own objects or through `op1f_rack_run`, and a wagon's page shows its value unmoved.

**A move lasts one block.** The next call is handed the value as set again. An effect's move plays in the same block. **An engine's move plays one block late**, about 1.45 ms: the voices of that block were rendered before the call. It is dropped at once when the wave was not called in the block after, so a pick of another LFO brings the value back at once.

**Only a moved value is rewritten.** A value you write as it was handed counts as no move: a knob left as handed keeps its word to the last bit. A value you change goes into the knob's word with its lower 16 bits cleared.

**`fresh`** tells a wave that its counters are stale: start the wave's phase again.

**The cost.** `cycles` is the most one call takes. A call that takes more than `OP1F_STAGE_CYCLES_OFF` switches the wave off at once. So do `OP1F_STAGE_OVER_CALLS` calls in one second over twice `cycles` and over `cycles` and `OP1F_STAGE_CYCLES_SPARE`. Off, it is never called and moves nothing, until its row is picked again in a list of LFOs, on any place, or the next start. A block is about 580,000 cycles and at most two waves run in a block (the synth's and the drum's), so a wave that computes a dozen numbers is cheap and 8,000 is room enough. The cost is not counted in level 6's sum, as an effect's is not.

**The mark.** A card with a wave names `op1f_wave_1` in a word behind `op1f_layer_1`: `tools/pack_build.py card` writes it from the recipe. A base from 35 to 46 would take the 36-byte table as a plain layer and never call the wave, so under such a base the loader leaves the pack out.

**Notes since the last call are not handed.** A wave that wants them asks for level 5's notes heard itself and reads its own counter.

The words are in the header, the section "Base 47: an LFO layer's wave". Where this page and the header disagree, the header is right.

An earlier build of this change, on base 42's sources, ran on one unit on 2026-11-27 with a test pack, `sway`. The wave was called once a block, about 689 times a second, and only for the sound that played and rode it: with the effect on and off, on a synth sound and on a drum sound. Its move was heard on one of the unit's own effects (`nitro`) and on a pack's engine (`sid`), and seen on a pack's effect's page (`crush`). The stored knob values stayed as they were, and one call far over its cost switched the wave off until its row was picked again. One warning was false: an effect "made before the waves", said once while a sound's effect was being changed. The base now says it only after a second of such blocks in a row.

The ranges of the unit's effects are not listed here: a wave is handed each knob's lowest and highest in the block (`effect_low`, `effect_high`).

This change on base 44's sources ran on the same unit the same night, beside `lfo` 12, `fx train` 18 and thirty more packs, with the same results, and the false warning did not come again. Not tried on a unit: `vocoder`, a train with more than one wagon, a restart with a sound that rides a wave, and a unit with no wave pack on this base.

## The helpers

Each helper takes your card, the 0-based index of the ask in your card's ask list (an `effect` ask with `"layer": true`, or an `lfo` ask), and either a slot (`place`) or a page mode (`which`). All three may be called only from your frame callback.

```cpp
int op1f_layer_start(const Op1fCard* card, unsigned ask, unsigned place);
int op1f_layer_end(const Op1fCard* card, unsigned ask, unsigned place);
int op1f_layer_page(const Op1fCard* card, unsigned ask, unsigned which);
```

**`op1f_layer_start`** begins riding the layer on `place` (`0`–`15`, or `OP1F_PLACE_MASTER` for an effect), similar to selecting it from the list, except the slot's current stock effect or LFO is left untouched (nothing is restored or changed). Any other pack effect or layer currently riding that slot ends first. The base writes its metadata field, and `fresh` is set on the next audio block. Use this to restore pack-managed state — for example, a sound saved before the layer existed.

| Return value | Meaning |
| --- | --- |
| `0` | The slot is riding the layer (including if it was already riding it) |
| `OP1F_BAD_NAME` | No matching layer ask on this card, or an invalid slot (the master bus for an LFO, or a drum slot for an LFO without `OP1F_LFO_DRUM` or on bases 35–36) |
| `OP1F_NOT_NOW` | Called outside your frame callback, or a preset load into that slot has not finished notifying the base yet — retry on the next frame |

**`op1f_layer_end`** ends the ride on `place`. The base removes its metadata field and leaves the underlying stock effect or LFO untouched (same type, knobs, and on/off state). Returns `0`, `OP1F_NOT_HERE` (slot is not riding this layer), `OP1F_BAD_NAME`, or `OP1F_NOT_NOW` (called outside your frame callback).

**`op1f_layer_page`** chooses which page T3 (for an effect) or T4 (for an LFO) displays for any slot riding the layer:

- `OP1F_LAYER_PAGE_UNIT`: the stock page of the underlying effect or LFO, as if no layer were active. Every ride starts in this mode.
- `OP1F_LAYER_PAGE_OWN`: your custom page — the document registered with `op1f_page_stand_in` ([level 5](level-5.md)), or the base's blank stand-in page showing the layer's name until you register one.

This setting applies to all slots riding the layer until changed again, and you can switch modes as often as needed. If either page is currently on screen, the switch takes effect the next time the firmware queries which screen to show. While your custom page is active, all keys and knobs go to your input callback first, as on any custom page. While the stock page is active, your input callback receives events as for a card without an active page. Returns `1` on success, or `0` if the ask is not a layer on this card, `which` is invalid, or the call came from outside your frame callback.

`lfo` 12 uses both modes: its four-UFO screen is `OP1F_LAYER_PAGE_OWN`, tapping T4 there switches to the underlying stock LFO page (`OP1F_LAYER_PAGE_UNIT`), and tapping T4 on the stock page (captured by its input callback) switches back to the UFOs (`OP1F_LAYER_PAGE_OWN`). The input callback only records the key event; the frame callback calls `op1f_layer_page`.

## Starting a ride after a load

**Wait a few frames after a sound loads into a slot before calling `op1f_layer_start` — do not call it on the load frame itself.** A ride started on the load frame can be ended by the base one frame later as a sound loaded without the layer (as noted at `op1f_layer_start` in the header). Wait a few frames after the load, call `op1f_layer_start`, and retry on subsequent frames while it returns `OP1F_NOT_NOW`. `lfo` 12 waits 4 frames, then retries once per frame for up to 120 frames.

## The mark

**From base 47, `op1f_wave_1` as well, for a wave (above).** A card with an effect that has `"layer": true` or with an `lfo` ask names `op1f_layer_1` in a word behind its level's mark: `tools/pack_build.py card` writes it from the recipe. Under a base before 35 the loader then leaves the pack out with `nobody offers the name it needs, op1f_layer_1`. There is no mark for drums: a pack whose layer must ride drum sounds checks the answer of `op1f_layer_start` (`OP1F_BAD_NAME` under base 35 or 36), and the owner's pick there does nothing.

## The lines the base writes

Slots are logged as `synth 1`–`synth 8`, `drum 1`–`drum 8`, and `the master`.

| Tag | Line prefix | Meaning |
| --- | --- | --- |
| `op1f_effects` | `effect: '<name>' of '<pack>' stands on the unit's own effect, a layer, entry <n> of the lists, <c> cycles a block declared` | Your effect layer is in the lists, once a start |
| `op1f_effects` | `effect: <place> rides '<name>'`, `effect: <place> rides nothing now: ...` | As for any effect ([level 8](level-8.md), "The lines the base writes") |
| `op1f_lfos` | `lfo: '<name>' of '<pack>' is a layer of the lists of LFOs, entry <n>, the drum's too` | Your LFO layer is in the lists, once a start. `the drum's too` when it has `OP1F_LFO_DRUM` |
| `op1f_lfos` | `..., a wave of <c> cycles a block declared` | Behind the line above, for a layer with a wave (base 47) |
| `op1f_lfos` | `lfo: the wave of '<name>' is switched off until its row is picked again: <n> cycles in one call, <c> declared` | The wave took too long once (base 47). The other form says `<n> calls in one second over twice its cost and its allowance, the most <m> cycles, <c> declared` |
| `op1f_lfos` | `lfo: the wave of '<name>' this period: <n> call(s), <m> cycles at most, <a> on average, <o> over` | What a wave cost in the last period (base 47) |
| `op1f_effects` | `effect: a wave rides <place>, whose effect was made before the waves: its knobs are out of reach until it is made anew` | A warning (base 47): that effect object was made before the base knew of the waves, so the wave is handed no knob of it until the unit makes it anew. Said once, and only after a second of the sound's blocks in a row with the effect on and that object in place: while the unit changes a sound's effect, such a block or two comes and goes, and says nothing |
| `op1f_effects` | `effect: a wave is handed no knob of <type>: its knob rows are not in order (<lo>..<hi>, <lo>..<hi>, <lo>..<hi>, <lo>..<hi>)` | A warning (base 47): the base reads the first four knobs of each type from the unit's rows and found them out of order, so that type's wave gets `effect_count` 0 |
| `op1f_lfos` | `lfo: <place> rides '<name>'` | The layer was picked there, started there, or found there at a start |
| `op1f_lfos` | `lfo: <place> rides nothing now: ...` | It is not there any more: another LFO was picked, a sound without it was loaded, the layer it names is not here, or the drum does not take the layer it names |
| `op1f_lfos` | `lfo: <place> rides '<name>', whose pack is not here: the sound plays its own LFO` | A warning: a sound saved on a layer whose pack is away |
| `op1f_lfos` | `lfo: the unit's list of LFOs could not be read ...` | A warning: no LFO layer is registered in this start |
| `op1f_cards` | `cards: '<pack>' asks for an LFO layer (its ask <n>) that is left aside: ...` | Why: its table (28 bytes or more; with a wave, `its wave does not lie in its pack on an even address` or `its wave's cost is not between 1 and 8000 cycles a call`), its name, a flag this base does not know, or more LFO layers than the base takes |
| `op1f_cards` | `page: '<pack>' stands in for the LFO's page of <place>, its document at <address>` | Your own page came up on T4 |

## Limits, in one place

| | |
| --- | --- |
| Effect layers | Effects of packs, layers or not: 128 in all, as level 8 |
| LFO layers | 8 of all packs together |
| A card | Level 8 or later for an `lfo` ask |
| Places for an effect layer | Every synth and drum sound, and the master |
| Places for an LFO layer | The synth's eight sounds; the drum's eight with `OP1F_LFO_DRUM`, from base 37 |
| Values on the knobs | None of the layer's: the knobs are the unit's |
| An LFO layer's sound work | None on the audio thread through the ask, but its wave from base 47 |
| An LFO table | 28 bytes or more; a wave at 36 or more when its `wave` is not 0, else a plain layer |
| A wave's cost | 1 to 8,000 cycles a call, declared; switched off over it, until its row is picked again |
| What a wave moves | An effect's four knob values, a pack engine's eight, for one block. Never the unit's own engines, the envelope or a stored word |
| An engine's move | Plays one block late |
| With `fx train` | The wagon under the lamp moves, the other wagons never |
| The helpers | From your frame function only |
| A ride after a load | A few frames after it; again on `OP1F_NOT_NOW` |
| The marks | `op1f_layer_1`, base 35 or later; `op1f_wave_1` for a wave, base 47 or later |

Base 35 ran on the maintainer's unit with a test pack of his: an effect layer on the master and on a synth sound's effect, and an LFO layer on a synth sound's LFO, with the lists, the picks, the pages and a restart. Base 37 ran with the same test pack on a drum sound's lists of effects and LFOs, and with `lfo` 12, whose `ufo` rode a synth sound and a drum sound beside the other packs. No example in this repository uses a layer yet. For a wave, see [its section](#an-lfo-layers-wave-base-47).
