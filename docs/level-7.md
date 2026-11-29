# Level 7: Per-Tape and Per-Sound Persistence, and Persistent Pages

Up through level 6, a pack stores its settings in its own folder, shared globally across every tape and sound. Level 7 lets a pack store data **inside the OP-1 Field's own sound and tape files**. Switching tapes automatically loads that tape's values, saving a synth preset bundles your values into the preset, and duplicating a tape copies them along with the audio.

Each stored value is a top-level JSON member inside the firmware's file under a key chosen by your pack, read and written as JSON text. The base never modifies or removes stock fields, so files containing pack values remain valid stock files that load cleanly on units without your pack or without open-field.

Level 7 also introduces `OP1F_PAGE_STAYS`, a flag that keeps a page attached to its mode across mode switches (below). Any pack at any level can use it.

The API definitions live in `module/build_r6e_card.h`. Where this document and the header disagree, the header is authoritative.

## The example: `dub`

[`dub`](../examples/dub/README.md) is the tempo-synced echo introduced in [level 6](level-6.md). It stores its three parameters (delay time, feedback, and wet level) in each tape file under the `dub_echo` key:

```json
"dub_echo": {"back":3,"level":0,"time":6,"version":1}
```

How this behaves in use:

- **Loading a tape** switches `dub` to that tape's saved parameters. Adjusting a knob updates the pending value, which is written out the next time the firmware saves the tape. Switching to another tape and back restores your settings.
- **Creating a new tape** initializes `dub` to its default dry settings, matching how the unit resets stock tape parameters.
- **Copying a tape** duplicates the `dub_echo` member along with the tape file, preserving the echo settings.
- **Opening an older tape** that lacks `dub_echo` loads `dub`'s fallback values from `dub.bin` and persists them into the tape going forward.

The inner `version` field belongs to `dub`'s own schema so future updates can migrate older data cleanly. Include a similar version field in your own stored objects.

## The ask

A card that stores values in firmware files specifies level 7 and includes one `keeps` ask. Here is `dub`'s:

```json
{ "kind": "keeps", "name": "dub", "changed": "dub_changed",
  "keys": [ { "name": "dub_echo", "files": [ "tape" ] } ] }
```

| Field | Description |
| --- | --- |
| `name` | Identifier used for the ask in log messages |
| `changed` | Callback notified when stored values load, change, or save (below), or `null` |
| `keys` | Up to 8 top-level keys, each specifying its `name` and which `files` store it: any combination of `"synth"`, `"drum"`, `"tape"`, and (from level 8) `"master"` |

Each card may have one `keeps` ask. Its generated source references `op1f_level_7`.

**Key names** must be 1 to 31 characters from `a`–`z`, `0`–`9`, and `_`. Keys already used by stock firmware files are never overwritten and are rejected by the pack tool. Prefix keys with your pack's name (like `dub_echo`) to avoid collisions. The four open-field packs use `op1f`, `op1f_mixer_ext`, `op1f_track`, and `op1f_duck`, and the base reserves `op1f_effect` and `op1f_engine` ([level 8](level-8.md) and [level 9](level-9.md))—the pack tool rejects those reserved names as well. If two packs claim the same key name, the pack whose filename sorts earlier wins and the later pack's key is ignored with a log message.

**Storage scopes** (`where` parameter in helpers and `changed`):

| Recipe file name | Header constant | Storage location |
| --- | --- | --- |
| `"synth"` | `OP1F_KEEP_SYNTH` | Synth presets and each of the 8 synth slots |
| `"drum"` | `OP1F_KEEP_DRUM` | Drum presets and each of the 8 drum slots |
| `"tape"` | `OP1F_KEEP_TAPE` | The active tape's metadata file |
| `"master"` | `OP1F_KEEP_MASTER` | Master effect storage managed by the base (the firmware has no user-writable master file); requires a level 8+ card ([level 8](level-8.md)) |

`which` selects the slot index (`0` to `7`) for synth and drum, and is `0` for tape and master.

## What a value can be

Supported JSON types are 32-bit signed integers (`-2147483648` to `2147483647`), `true`, `false`, `null`, strings (containing no NUL bytes), and arrays or objects of these nested up to four levels deep. Object keys must be unique within an object.

- **Integers only—no floats.** Numbers with decimal points or exponents are rejected: `op1f_value_set` returns `OP1F_BAD_VALUE`, and any member containing one in a file is skipped on load. Represent fractional quantities as scaled integers or strings.
- Object keys are serialized in alphabetical order after round-tripping through a file. Do not depend on key insertion order.
- A single value's JSON text cannot exceed 2,048 bytes. All pack values stored on a single slot or tape share a 4 KiB budget in the base (roughly equal to their JSON text size); exceeding it causes `op1f_value_set` to return `OP1F_TOO_LARGE`.

## Being told: `changed`

```cpp
extern "C" void dub_changed(unsigned where, unsigned which, unsigned how) {
    if (where != (unsigned)OP1F_KEEP_TAPE || which != 0 || how > 31u) return;
    told |= 1u << how;
    if (how == (unsigned)OP1F_KEPT_LOADED || how == (unsigned)OP1F_KEPT_MADE) last_load = how;   // of two loads in one frame, the later counts
}
```

The base invokes `changed` on the display thread before frame functions run, outside your frame function. Like level 5's `shown`, **record the notification in simple flags and do nothing else there**; read the updated values in your frame function. `how` is one of:

| `how` | Event |
| --- | --- |
| `OP1F_KEPT_LOADED` | A preset was loaded into the slot, or the unit switched to an existing tape |
| `OP1F_KEPT_MADE` | (Tape only) A newly created tape (tape list T3, containing no pack values) or a copied tape (shift + T3, carrying the source tape's values) was loaded |
| `OP1F_KEPT_ENGINE` | The slot's engine changed; stored values remain attached to the slot |
| `OP1F_KEPT_SAVED` | Values were written out to a saved preset or to the tape file |
| `OP1F_KEPT_START` | Boot initialization: the slot's previously persisted values are ready (or none existed) |
| `OP1F_KEPT_DROPPED` | Boot initialization: stored values for the slot no longer matched the sound currently in that slot and were discarded |

**Preset browsing triggers frequent loads.** The firmware previews presets as the user scrolls through the sound list, so `changed` can deliver `OP1F_KEPT_LOADED` for the same slot on consecutive frames. Read your values each time and keep load handling lightweight.

**`OP1F_KEPT_MADE` replaces `OP1F_KEPT_LOADED`** for newly created or copied tapes. Read any stored values first, then reset tape-scoped pack state to match stock behavior for a new or copied tape (for example, the firmware resets tracks 1–4 levels and pans, and `8 tracks` does the same for tracks 5–8). Switching to an existing tape (`OP1F_KEPT_LOADED`) preserves its saved state.

## Reading and setting

| Helper | Behavior |
| --- | --- |
| `op1f_value_get(card, where, which, key, out, room)` | Writes the value's NUL-terminated JSON text into `out` (up to `room` bytes) and returns its length in bytes |
| `op1f_value_set(card, where, which, key, text)` | Parses and stores `text` as the value, or clears the pending value when `text` is `0`. Returns `0` on success |

Both helpers may only be called from your frame function. Error returns:

| Return code | `op1f_value_get` | `op1f_value_set` |
| --- | --- | --- |
| `OP1F_NO_FILE` | No value stored for that key | — |
| `OP1F_TOO_LARGE` | `room` is too small (nothing written) | JSON exceeds 2,048 bytes, or slot/tape 4 KiB budget would be exceeded |
| `OP1F_BAD_VALUE` | — | Invalid JSON or unsupported value type |
| `OP1F_BAD_NAME` | Key is not listed in your ask for that `where` scope | Same |
| `OP1F_NOT_NOW` | Called outside your frame function | Called outside your frame function, **a tape just loaded before `changed` notified your pack**, or another thread modified the slot concurrently |

### When the base says not now

During a tape switch, there is a brief window where the new tape has loaded but `changed` has not yet notified your pack. During that window, `op1f_value_set` returns `OP1F_NOT_NOW` for the tape so stale values from the previous tape cannot overwrite the newly loaded tape.

**Retry silently on the next frame.** On the following frame, `changed` delivers the load notification first, your frame function reads the new tape's values, and subsequent writes succeed. `OP1F_NOT_NOW` is normal on every tape switch—do not log it as an error or fall back to local storage. `dub` handles it like this:

```cpp
static void tape_keep() {
    if (!keeps.tape || keeps.load_waits) return;              // nothing set over a tape whose load is still to be taken
    if (keeps.held && keeps.held_time == state.time && keeps.held_back == state.back && keeps.held_level == state.level) return;
    text_kept(state.time, state.back, state.level);
    int answer = op1f_value_set(&op1f_card_dub, OP1F_KEEP_TAPE, 0, KEPT, keeps.text);
    if (answer == OP1F_NOT_NOW) return;                   // not now: set at the next frame, nothing said
    if (answer != 0) {
        keeps_off(answer);
        state.changed = 1;                                // dub.bin keeps them now: written at the page's close
        return;
    }
    ...
}
```

Reads follow the same pattern—if `op1f_value_get` returns `OP1F_NOT_NOW`, keep the pending load flag set and retry on the next frame:

```cpp
static void tape_loaded(int made) {
    int got = op1f_value_get(&op1f_card_dub, OP1F_KEEP_TAPE, 0, KEPT, keeps.text, sizeof keeps.text);
    if (got == OP1F_NOT_NOW) return;                      // not now: asked again at the next frame, nothing said
    ...
}
```

Any other error code indicates a real failure; `dub` then falls back to `dub.bin` and logs the switch once.

## When values reach the files

**Packs cannot force the firmware to save.** Your values are written whenever the firmware saves the enclosing file—into a preset when the user saves a patch, and into the tape file when the unit flushes tape metadata. Until then, the base holds your values in memory and emits `OP1F_KEPT_SAVED` once they are written.

For synth and drum slots, the base also caches each slot's values across reboots in `user/pf/.sounds`. At boot, you receive `OP1F_KEPT_START` for each slot with cached values. If the user loaded a different sound into a slot while your pack or the base was absent, the cached values no longer match that sound; the base discards them and sends `OP1F_KEPT_DROPPED`.

**Clearing a value** (`op1f_value_set` with `text == 0`) stops the base from writing that member in future saves, but the base only adds or updates members and never strips existing keys from a file. To explicitly clear a value already present in a tape file, set it to `null`.

## When your pack, or the base, is away

- **Pack uninstalled.** The base preserves unknown pack keys across preset re-saves and tapes for all active asks plus up to 64 key names remembered from earlier boots.
- **Base absent** (booted with help held, or open-field uninstalled). Stock firmware parses its files normally and ignores unrecognized JSON members; no stock data is affected.
- **Safe writes.** The base never creates, edits, or deletes stock firmware keys. It writes only declared pack keys from validated JSON, and if a write cannot complete cleanly it aborts the write entirely and logs the failure.

One rare race condition to be aware of: if the firmware is already in the middle of saving the old tape at the exact moment a tape switch begins, a value from the old tape can land in the new tape's file. If the new tape has its own value for that key, the base corrects it automatically; if the new tape had none, the stray value persists until your pack writes that key again, and the base logs a warning. Writing your pack's current values after every load (as `dub` does) ensures this has no lasting effect.

## A page that stays with its mode

By default, switching modes closes any open pack page. Passing `OP1F_PAGE_STAYS` to `op1f_page_show` keeps the page associated with its mode instead:

```cpp
op1f_page_show(&op1f_card_mine, document, OP1F_PAGE_STAYS);
```

- **Mode switches preserve the page.** When the user switches to another mode, the page is hidden rather than closed (`page` becomes `0` and input routes normally). Returning to the original mode restores your page immediately with no intermediate frame of the stock screen—pressing the synth key from the mixer returns straight to your page rather than the synth's default screen.
- **Temporary shelving.** If another pack's page or a stand-in sequencer page takes the screen while you are in another mode, your persistent page is shelved. Once that page closes, your page resumes waiting, and switching back to its mode still restores it immediately (even directly from the other page).
- **Coexistence with stand-in pages.** If your mode also has an active stand-in page (such as a pack effect page on T3 or an engine page on T1), your persistent page restores on top with the stand-in underneath, preserving the original stack order.
- **Closing conditions.** The page closes (with a log message) if your pack calls `op1f_page_close` from any mode, if the active instrument changes while it is waiting (a synth page does not reappear after switching to drum), or if another `OP1F_PAGE_STAYS` page takes its place.
- **Single persistent slot.** Only one page can persist at a time—the top page when a mode change occurs, provided it has `OP1F_PAGE_STAYS`. Any pages stacked beneath it close normally. Pages pushed over it within its own mode behave like normal stacked pages.
- The base's confirmation overlay can appear over a persistent page without disturbing it.
- If your pack calls `op1f_page_show` while its persistent page is waiting in another mode, the new page replaces it in the current mode and only persists if `OP1F_PAGE_STAYS` is passed again.

`OP1F_PAGE_STAYS` requires no capability symbol. `fx train` uses this flag so its chain view reappears immediately when returning from the mixer or tape.

## The lines the base writes

| Log prefix | Meaning |
| --- | --- |
| `keeps: '<pack>' keeps <n> value(s) in <files>` | `keeps` ask active, logged once at boot |
| `keeps: '<pack>' asks to keep '<name>', which ...: left aside` | Key rejected, with the reason |
| `keeps: '<name>' of '<pack>' written into the tape (<n> bytes)` | Value flushed to the tape file (sound writes name the preset or slot) |
| `keeps: '<name>' of '<pack>' not written into ...: <why>` | Write aborted and why |
| `keeps: '<name>' of '<pack>' was not taken from a file: <why>` | Stored JSON member could not be loaded as a valid value |
| `keeps: the tape loaded as a new tape or a copy` | `OP1F_KEPT_MADE`, including how many pack values were present |
| `keeps: '<name>' of '<pack>' of the tape before may have reached the tape loaded during its save` | The rare save-during-switch race described above |
| `keeps: <n> slot(s) of sounds with values read from the base's file, <n> let go` | Boot summary of slot values restored vs. dropped |
| `page: '<pack>' stays with mode <n> while the unit is in mode <n>` | Persistent page waiting for its mode |
| `page: '<pack>' shown again in mode <n>, as it stayed` | Persistent page restored upon returning to its mode |
| `page: '<pack>' set aside while another page takes the screen in mode <n>` | Persistent page temporarily shelved while another page is active in another mode |

## Limits, in one place

| Limit | Value |
| --- | --- |
| `keeps` asks per card | 1 |
| Keys | 8 per ask, 64 names remembered across boots |
| Key name | 1 to 31 characters from `a`–`z`, `0`–`9`, `_` |
| Single value | 2,048 bytes of JSON text, nested up to 4 levels deep, integers only |
| Combined values per slot or tape | 4 KiB |
| Persistent (`OP1F_PAGE_STAYS`) pages | 1 at a time |
