# Layers: custom entries over stock effects and LFOs (bases 35 and 37)

A [level 8](level-8.md) effect attaches to a stock effect and replaces it: wherever the pack effect is active, the stock effect is bypassed. A **layer** does not replace anything. It adds a custom entry to one of the stock lists, and when a slot rides it, the underlying stock effect or LFO remains active and runs as usual — regardless of what the user, another pack, or MIDI selects underneath. Your pack's behavior runs on top.

- **Base 35** introduces layers: an effect ask can be declared as a layer in the effect lists, and a new ask kind, `lfo`, adds a layer to the LFO list. Three helper functions start a ride, end a ride, and choose which page is shown.
- **Base 37** extends LFO layers to drum sounds.

Neither increments the card level, which stays at 10. A card with a layer references the marker symbol `op1f_layer_1`, so the loader skips it on bases earlier than 35.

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

The descriptor is `Op1fLfo` — just the 28-byte header. An LFO layer has **no audio-thread callback**. A pack that modifies audio directly does so via level 6 stages or, like `lfo`, through its own patch table.

**The firmware never sees the layer name.** No selection, saved file, or firmware-written list ever contains the LFO layer's name. Saved sounds always retain their underlying stock LFO, while the base's `op1f_lfo` field records the layer.

**Valid slots.** Synth slots `0`–`7`. With `OP1F_LFO_DRUM`, also drum slots `OP1F_PLACE_DRUM` + slot (`8`–`15`) starting in base 37. Never the master bus, which has no LFO.

**Drum sounds and `OP1F_LFO_DRUM`.** The entry appears in the drum LFO list regardless of the flag, because the firmware populates synth and drum LFO lists from the same table. Without the flag — or on bases 35 and 36 — selecting it on a drum sound starts no ride and passes nothing to the firmware, leaving the drum sound's LFO wherever the cursor previously left it. Bases 35 and 36 accept the flag but restrict rides to synth sounds.

**`shown(where, how)`** follows the same contract as an effect's `shown` callback ([level 8](level-8.md), "The page on T3"): `where` is the slot (`0`–`15`), `how` is `OP1F_SHOWN_UP` (OR'd with `OP1F_SHOWN_OFF` while the underlying stock LFO is disabled), and `0` when your page leaves the screen. It is not called while the stock LFO page is shown.

`op1f_riding(card, ask)` returns a bitmask with bit `n` set for slot `n`, just as for effects. Parameter helpers return `OP1F_BAD_NAME`.

**Up to 8 LFO layers** are supported across all loaded packs combined (`OP1F_LFOS_MOST`). Excess or invalid asks are skipped with a log message while the rest of the card loads.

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

A card containing an effect ask with `"layer": true` or an `lfo` ask emits `op1f_layer_1` right after its level marker; `tools/pack_build.py card` generates this automatically from the recipe. On bases before 35, the loader skips the pack with `nobody offers the name it needs, op1f_layer_1`. There is no separate marker symbol for drum LFO support: a pack that requires drum rides can check the return value of `op1f_layer_start` (`OP1F_BAD_NAME` on bases 35–36), and selecting the entry in the drum LFO list does nothing on those bases.

## The lines the base writes

Slots are logged as `synth 1`–`synth 8`, `drum 1`–`drum 8`, and `the master`.

| Tag | Line prefix | Meaning |
| --- | --- | --- |
| `op1f_effects` | `effect: '<name>' of '<pack>' stands on the unit's own effect, a layer, entry <n> of the lists, <c> cycles a block declared` | Effect layer registered in the lists (logged once per boot) |
| `op1f_effects` | `effect: <place> rides '<name>'`, `effect: <place> rides nothing now: ...` | Same as standard effects ([level 8](level-8.md), "The lines the base writes") |
| `op1f_lfos` | `lfo: '<name>' of '<pack>' is a layer of the lists of LFOs, entry <n>, the drum's too` | LFO layer registered in the lists (logged once per boot); `the drum's too` appears when `OP1F_LFO_DRUM` is set |
| `op1f_lfos` | `lfo: <place> rides '<name>'` | Layer selected, started via helper, or restored at boot on that slot |
| `op1f_lfos` | `lfo: <place> rides nothing now: ...` | Ride ended: another LFO was selected, a sound without the layer was loaded, the referenced layer is missing, or the drum slot does not accept that layer |
| `op1f_lfos` | `lfo: <place> rides '<name>', whose pack is not here: the sound plays its own LFO` | Warning: a loaded sound references a layer whose pack is not installed |
| `op1f_lfos` | `lfo: the unit's list of LFOs could not be read ...` | Warning: no LFO layers were registered on this boot |
| `op1f_cards` | `cards: '<pack>' asks for an LFO layer (its ask <n>) that is left aside: ...` | Skipped ask: invalid descriptor, invalid name, unknown flag, or limit reached |
| `op1f_cards` | `page: '<pack>' stands in for the LFO's page of <place>, its document at <address>` | Your custom page was displayed on T4 |

## Limits, in one place

| | |
| --- | --- |
| Effect layers | Counted toward the 16-effect total across all packs (same as level 8) |
| LFO layers | 8 across all packs combined |
| Card level | Level 8 or later required for an `lfo` ask |
| Valid slots (effect layer) | All 8 synth sounds, all 8 drum sounds, and the master bus |
| Valid slots (LFO layer) | All 8 synth sounds; all 8 drum sounds with `OP1F_LFO_DRUM` from base 37 |
| Knobs / parameters | None owned by the layer; knobs belong to the underlying stock effect or LFO |
| LFO layer audio processing | No audio-thread callback via the ask |
| Helper calling context | Frame callback only |
| Starting a ride after load | Wait a few frames after load; retry on `OP1F_NOT_NOW` |
| Marker symbol | `op1f_layer_1` (base 35 or later) |

Base 35 was tested on an OP-1 Field with a test pack running an effect layer on the master bus and a synth sound, and an LFO layer on a synth sound, covering list selection, page switching, and reboot persistence. Base 37 was tested with the same test pack on drum effect and LFO lists, and with `lfo` 12 running `ufo` on both synth and drum sounds alongside other packs. No example pack in this repository uses layers yet.
