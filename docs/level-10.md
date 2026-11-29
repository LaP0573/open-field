# Level 10: reading modulated parameter values

Levels 8 and 9 give custom effects and synth engines parameters controlled by the knobs, and `op1f_param_get` reports each knob's current setting. However, an LFO routed to a parameter modulates it block by block while the knob position stays fixed—and packs that apply offsets to firmware knob words (such as `lfo`, which adds four extra LFOs) do the same. The audio callback receives the modulated value, so a page displaying `op1f_param_get` shows a static number even while the user hears the parameter sweeping.

Level 10 adds a single helper, `op1f_param_heard`, which returns the most recent parameter value actually passed to the audio callback, in your parameter units, with all LFO modulation included, and from base 47 the modulation of an LFO layer's wave ([layers](layers.md#an-lfo-layers-wave-base-47)). Drawing this value lets your page animate LFO motion just as some built-in pages do.

The API definitions are in `module/build_r6e_card.h`. If this document and the header disagree, the header is authoritative.

## Why it's there

This surfaced when testing the first version of `pluck` on hardware: routing an LFO to `drift` audibly modulated the pitch, while the `drift` readout on `pluck`'s page never moved. Audio synthesis was working properly, but the page was reading the knob setting rather than the modulated value.

## The examples: the four of levels 8 and 9

[`crush`](../examples/crush/README.md), [`ping`](../examples/ping/README.md), [`pluck`](../examples/pluck/README.md), and [`fold`](../examples/fold/README.md) all display modulated values via `op1f_param_heard`, and therefore target level 10.

To see it with `pluck`: select `pluck` on a synth patch (**shift** + **T1**), route a built-in LFO to `drift` on the LFO page (**T4**), open `pluck`'s page (**T1**), and hold a key. The `drift` readout moves with the LFO; after releasing the key, it settles back to the knob setting. The same applies to `crush` on a synth patch with an LFO routed to `bits`.

## The mark

A pack that calls `op1f_param_heard` requests level 10 in its recipe, just like any other level:

```json
"card": { "level": 10, "frame": "pluck_frame", "pick": null, "pictures": false, "input": null, "folders": [], "asks": [ ... ] }
```

A level 10 card has the exact same 64-byte layout and ask kinds as level 9—level 10 adds no new ask kinds or struct fields. The generated card source references the capability symbol `op1f_level_10` automatically, so on a base older than level 10 the loader skips the pack with `nobody offers the name it needs, op1f_level_10`. A level 10 base also exports `op1f_level_1` through `op1f_level_9`.

Accordingly, `crush` and `ping` declare level 10 even though they only use level 8 `effect` asks, because they call `op1f_param_heard`. Packs that do not call `op1f_param_heard` can remain at the level required by their asks so they continue to run on older bases.

## The helper

```cpp
int op1f_param_heard(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
```

Takes the same arguments as `op1f_param_get`: your card pointer, the index of your `effect` or `engine` ask, the `place` (patch slot or master for an effect; synth slot for an engine), and the 0-based parameter `index`. Writes the value to `out`.

| Returns | Condition |
| --- | --- |
| `0` | `out` holds the last modulated value used by the audio callback, clamped to `[low, high]` |
| `OP1F_NOT_HERE` | Your effect or engine is not currently active at `place` |
| `OP1F_BAD_NAME` | No `effect` or `engine` ask matches `ask`, or `index` is out of range |
| `OP1F_NOT_NOW` | Called outside your frame or input function |

Callable from frame and input functions. It does not block or mask interrupts, making it inexpensive to call for every parameter on every frame.

**Fallback when idle.** If the place has not processed audio recently, `op1f_param_heard` returns the unmodulated knob setting, matching `op1f_param_get`. "Recently" means within the last eight blocks (~12 ms). For a synth engine, this happens when no voice of that patch is active; for an effect, when its patch is not active or when bypassed without `tails`. Releasing all keys therefore returns the display to the knob setting. An effect on the master bus runs every block, so its page shows modulated values continuously while the master bus is active.

**Read-only.** To modify a parameter, call `op1f_param_set` from your frame function as before. Read with `op1f_param_heard` and write with `op1f_param_set` so the page always reflects what is audible.

**Independent of built-in UI pages.** `op1f_param_heard` does not read from stock pages. The base snapshots the modulated values it passes to your audio callback and serves reads from that copy.

## Drawing it

`pluck` redraws its eight parameters on every frame while its page is visible, arranged in two rows with each value in its knob color above its label:

```cpp
static void paint(void* canvas, u32 where, u32 how) {
    char text[12];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        int value = 0;
        int got = op1f_param_heard(&op1f_card_pluck, ASK, where, i, &value);
        if (got == 0) put_number(text, value);
        else { text[0] = '-'; text[1] = 0; }
        u32 top = i < 4u;
        int middle = MIDDLES[i & 3u];
        centred(canvas, middle, top ? TOP_Y : LOW_Y, text, COLOURS[i & 3u], top ? TOP_SCALE : LOW_SCALE);
        centred(canvas, middle, top ? TOP_NAME_Y : LOW_NAME_Y, NAMES[i], NAME_GREY, 1);
    }
    ...
}
```

`where` is the synth slot whose page is visible, as reported by `shown`. Any non-zero return value draws `-`, preventing stale values from appearing during the frame an engine is deselected. The other three examples follow the same pattern with their own layouts. Updating all four examples from their initial versions required changing just one call: `op1f_param_get` to `op1f_param_heard`.

Numbers updating every frame can be hard to read. If a readout flickers, draw a bar or show the modulated value smaller alongside the static knob value—both helpers take identical arguments.

## The lines

Level 10 adds no log messages of its own. A pack skipped for a missing `op1f_level_10` symbol produces the standard loader log line.

## Limits, in one place

| Limit | Value |
| --- | --- |
| Scope | Parameters of your pack's own effects and synth engines at built-in places |
| Idle fallback | Reverts to unmodulated knob value after 8 blocks (~12 ms) without a render or effect call at that place |
| Callable from | Frame function and input function |
| Card | Level 10, same 64-byte layout and ask kinds as level 9 |

Level 10 is the latest numbered level of the base. Features added from base 33 onward use standalone capability symbols instead of incrementing the level number ([the base](base.md#after-level-10-parts-with-a-mark-of-their-own)). Level 10 has been verified on a host machine against the base code by injecting LFO modulation and reading it back, though it has not yet been visually confirmed on hardware. If values do not move with an LFO on an OP-1 Field, open an issue.
