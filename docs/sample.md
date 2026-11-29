# Sample buffers and tape drops (base 39)

**Drum sounds (base 43).** With a [drum engine](drum-engine.md) ask on your card, `op1f_sample_drop(card, ask, OP1F_PLACE_DRUM + slot)` drops a lifted tape clip into a drum sound riding that engine. The firmware runs the same asynchronous import as pressing Drop on the stock drum sampler page, writing the audio into the drum sampler's buffer. Validation, return codes, tickets, and `done` match synth drops; the buffer limit is the drum sample memory — 1,764,000 halfwords (882,000 stereo frames). Because the firmware persists drum sampler buffers across reboots natively, `dropped` reads `0` after a reboot and the buffer contains whatever the firmware loaded. Log messages say `drum` in place of `synth`.

Every synth sound and every drum sound on the OP-1 Field has an associated sample buffer, regardless of which engine it plays. The stock sampler reads from it, and pressing Drop on the sampler page copies audio lifted from tape into it. Starting in base 39, a synth sound running your custom engine ([level 9](level-9.md)) can accept lifted tape clips the same way. `op1f_sample_drop` queues the firmware to render the lifted clip into a synth sound running one of your card's engines — asynchronously, a few frames later, just as for the stock sampler — and persists the clip across reboots. `op1f_sample_get` inspects the sample buffer of any synth or drum sound (regardless of engine) so your `render` callback can play it.

This does not increment the card level (which stays at 10) or change the card layout. Base 39 adds two helpers, two error codes, and the marker symbol `op1f_sample_1` ([below](#the-mark)). Packs that call neither helper run unchanged, and the stock sampler and its Drop key behave as before.

The API declarations are in `module/build_r6e_card.h`, under "Base 39: a sound's sample". If this document and the header disagree, the header is authoritative.

## What the owner meets

Suppose your engine is `grain`, loaded on synth sound 2:

- **Lift.** In tape mode, the user lifts a clip with the Lift key — from a single track or multiple tracks — just as for the stock sampler.
- **Drop.** On synth sound 2, T1 shows your engine's page and the user presses Drop. Your input callback handles the key: on key-down it fades active voices, and on key-up it requests the drop.
- **Playback.** A few frames later the clip is in the sound's sample buffer. Your frame callback sees the drop complete, hands the buffer details to `render`, and the keyboard plays it.
- **Reboot.** The clip survives power cycles, becoming available roughly 4 seconds after the first frame.
- **Stock sampler.** Any sound running the stock `sampler` still uses its built-in Drop key on its own page as before.

The base does not hardcode a key: any key or knob event delivered to your input callback on the key thread can request a drop. Key 11 is Drop (matching the stock sampler); key 10 is Lift.

## How, in order

1. **On key-down, fade out voices on that sound.** The firmware does not mute audio during a drop. While it overwrites the buffer, any active voice reading it will output corrupted audio (it will not fault), so your engine should fade out to avoid clicks.
2. **On key-up, request the drop** from your input callback: call `op1f_sample_drop(card, ask, place)`, where `ask` is your engine's index in your card's ask list and `place` is the synth slot (`0`–`7`). The call does not block. It returns a positive ticket (`>= 1`), or a negative error code if rejected (in which case nothing is queued).
3. **In your frame callback, poll `op1f_sample_get`** for that slot every frame until `done` matches your ticket. On hardware this takes 3–4 frames.
4. **Check `answer` and `dropped`.** `answer` is the number of frames written (`>= 0`), or a negative error code if the drop failed asynchronously with nothing written. Pass `data`, `dropped`, and `stereo` to `render` via shared state, then resume voice playback.

The example below handles the Drop key on your engine's page. `on_page` tracks which synth slot currently displays your page (`8` when none), updated by your engine's `shown` callback ([level 9](level-9.md#the-page-on-t1-the-knobs-the-lfos), "The page on T1, the knobs, the LFOs"). `render` fades out while `quiet` is non-zero. `set_sample` updates the fields read by `render`, writing length `0` first and the new length last so `render` never pairs a new length with an old buffer address.

```cpp
static volatile unsigned on_page = 8, place, quiet, asked;           // single words, shared with render and shown

extern "C" int grain_input(const Op1fInput* e) {
    if (e->key != 11) return 0;                                      // Drop key
    if (e->what == OP1F_DOWN && on_page < 8) {                       // on our engine's page: fade out first
        place = on_page;
        quiet = 1;
        return 1;
    }
    if (e->what != OP1F_UP) return 0;                                // UP only arrives for a DOWN we consumed
    int ticket = op1f_sample_drop(&op1f_card_grain, 0, place);       // ask 0: our engine
    if (ticket > 0) asked = ticket;
    else if (!asked) quiet = 0;                                      // rejected immediately, no drop in flight
    return 1;
}

extern "C" void grain_frame(const Op1fFrame* now) {
    Op1fSample got;
    if (!asked || op1f_sample_get(&op1f_card_grain, place, &got) != 0 || got.done != asked) return;
    if (got.answer >= 0) set_sample(got.data, got.dropped, got.stereo);
    asked = 0;
    quiet = 0;
}
```

## The answers

`op1f_sample_drop` returns immediately:

| Return value | Meaning |
| --- | --- |
| `>= 1` | Ticket number. The firmware runs the drop asynchronously; poll `done` via `op1f_sample_get` |
| `OP1F_NOT_NOW` | Called outside your card's input callback, or for an event whose `thread` is not `OP1F_KEY_THREAD` (note keys 13–53 or Shift; see [level 4](level-4.md#the-thread-an-event-came-on)); disk mode is open; or the sound's sample is currently being restored after boot |
| `OP1F_BAD_NAME` | No matching engine ask at that index on your card, or `place` is not a synth slot. On base 39, drum slots (`OP1F_PLACE_DRUM` + slot) return this. From base 43 onward, a drum slot is accepted with your card's [drum engine](drum-engine.md) ask (kind 12); any other ask for a drum slot returns this |
| `OP1F_NOT_HERE` | The slot is not currently playing that engine, or a preset load into that slot has not finished notifying the base yet |
| `OP1F_BUSY` | Another drop (yours or another pack's) is already in flight, or the firmware has other pending clipboard work. Retry on a later key press |
| `OP1F_EMPTY` | No lifted tape clip is on the clipboard — either empty, or holding a copied sound (pressing Lift on the sampler page copies a sound) |
| `OP1F_TOO_LARGE` | At the sound's channel count, the lifted clip exceeds the buffer memory (`room`) |
| `OP1F_FAILED` | The sound's sample buffer was not found at its expected address, a lifted track cannot be rendered by the firmware, or the firmware rejected the drop. Check the log for details |

Conditions can change between queuing and execution (for example, loading a different sound into the slot or copying a sound onto the clipboard). The base re-validates preconditions when the firmware executes the job; `answer` then reports either the frames written or one of `OP1F_NOT_HERE`, `OP1F_EMPTY`, `OP1F_TOO_LARGE`, `OP1F_NOT_NOW`, or `OP1F_FAILED`, with nothing written to the buffer or disk.

`op1f_sample_get(card, place, out)` populates `out` for any synth slot (`0`–`7`) or drum slot (`OP1F_PLACE_DRUM` + slot). Must be called from your frame callback only. Returns `0` on success, or `OP1F_BAD_NAME` (invalid slot or inactive card), `OP1F_NOT_NOW` (called outside your frame callback), or `OP1F_FAILED` (sample buffer not found; only `bytes` is written). It makes no calls into stock firmware.

## What `op1f_sample_get` hands

`Op1fSample` (36 bytes as of base 39):

| Field | Meaning |
| --- | --- |
| `bytes` | Size in bytes written by the base. Future bases may append fields; only read fields within `bytes` |
| `data` | Pointer to 16-bit PCM sample data (interleaved left/right when stereo). Fixed address for the entire session; share it with `render` via your own state |
| `stereo` | `1` for stereo or `0` for mono, matching the sound's current channel configuration |
| `room` | Buffer memory limit in frames at that channel count: 264,600 stereo frames or 529,200 mono frames for a synth sound. A drop never exceeds `room` |
| `capacity` | The firmware's per-sound frame cap, set when a sound loads. On a slot never loaded with a preset, this may slightly exceed `room`. A drop writes at most `capacity` frames |
| `dropped` | Frame count of the last drop into this slot, or of the clip restored at boot. Resets to `0` when another sound is loaded into the slot |
| `ticket` | Ticket number of an active (queued or running) drop into this slot, or `0` if none |
| `done` | Ticket number of the last completed drop into this slot, or `0` if none since boot |
| `answer` | Result of `done`: frames written (`>= 0`), or a negative error code if rejected during execution |

## What the unit never lets happen

- **Concurrent drops.** Only one drop runs at a time across the entire device, regardless of which pack requests it. A second request returns `OP1F_BUSY` without queuing anything.
- **Buffer overflow.** Clips larger than `room` are rejected with `OP1F_TOO_LARGE` rather than truncated. However, the firmware's own renderer caps output at `capacity` frames (just as for the stock sampler), so when `capacity < room`, a longer clip is truncated at `capacity` and `answer` reports how many frames were written.
- **Dropping into another engine's slot.** A pack may only drop into a synth slot running one of its own engines (or, from base 43, a drum slot riding its drum engine). Stock `sampler` sounds use their built-in Drop key, and slots on another pack's engine belong to that pack.
- **Pack code running on the clipboard queue.** None of your pack code runs outside your own callbacks. The base wraps the firmware's drop job with its checks, and your frame callback learns the outcome from `op1f_sample_get`.

## Tracks, channels, files and a restart

- **Multiple tracks.** A clip lifted from multiple tracks is mixed identically to how the stock sampler mixes it.
- **`8 tracks`.** With `8 tracks` installed, clips lifted from tracks 5–8 drop just like tracks 1–4. Without a pack that renders tracks 5–8, lifting those tracks returns `OP1F_FAILED`.
- **Channels.** The drop renders at the sound's current channel count (`stereo`). A stereo buffer holds half as many frames as a mono buffer.
- **While tape is playing.** Dropping during tape playback works like any other drop.
- **Files.** A successful drop causes the firmware to write the sound's sample file and synth preset index, just as for the stock sampler. The base writes no sample files itself; it records only the clip's frame count and channel count alongside your engine ride in its own store.
- **Reboot restoration.** Roughly 4 seconds after the first frame, the base restores the dropped clip from the firmware's sample file into each synth sound that still plays a pack engine with matching channel count. `dropped` reads `0` until restoration completes, and calling `op1f_sample_drop` on that slot while restoration is in progress returns `OP1F_NOT_NOW`. The first 8 sample values (4 stereo frames) of a restored buffer are not overwritten — they retain what boot left there, so a checksum over the buffer differs slightly from immediately after the drop. A new drop overwrites them again.
- **Loading a sound** into the slot resets `dropped` to `0` and stops restoring the previous clip on subsequent reboots.

## The mark

A pack calling `op1f_sample_drop` or `op1f_sample_get` requires base 39. Because both symbols are imported directly, an older base's loader skips the pack with `nobody offers the name it needs`. Reference `op1f_sample_1` as well (for example, in a log call) so the loader names the missing marker symbol instead.

To support older bases as well, omit the marker symbol, declare both helpers weak, and check that their addresses are non-null before calling:

```cpp
extern "C" int __attribute__((weak)) op1f_sample_drop(const Op1fCard* card, unsigned ask, unsigned place) OP1F_NAMED("op1f_sample_drop");
extern "C" int __attribute__((weak)) op1f_sample_get(const Op1fCard* card, unsigned place, Op1fSample* out) OP1F_NAMED("op1f_sample_get");

int ticket = op1f_sample_drop ? op1f_sample_drop(&op1f_card_grain, 0, place) : 0;   // 0: base lacks drop support
```

## The lines the base writes

Slots are logged as `synth 1`–`synth 8` (and `drum 1`–`drum 8` from base 43). Log tags are `op1f_sample` for drops and `op1f_sample_restore` for post-boot restoration.

| Tag | Line prefix | Meaning |
| --- | --- | --- |
| `op1f_sample` | `sample: drop <t> into synth <n> for '<engine>': queued` | Request accepted with ticket `<t>` |
| `op1f_sample` | `sample: drop <t>: <f> frames rendered (stereo <s>, room <r>) after <k> frame(s)` | Drop completed; `answer` is `<f>` |
| `op1f_sample` | `sample: drop <t> into synth <n> refused in the unit's turn: <answer>, <why>, after <k> frame(s)` | Warning: rejected during async execution; nothing written |
| `op1f_sample` | `sample: drop <t>: lost from the unit's queue, not done` | Warning: `answer` is `OP1F_FAILED` |
| `op1f_sample` | `sample: '<pack>' asked a drop into <place> (ask <a>): <answer>, <why>` | Warning: rejected immediately. For `OP1F_TOO_LARGE`, includes clip frames and `room`. Repeated identical rejections are deduplicated (`sample: the refusal above came <n> time(s) more`), capped at 32 lines per boot (`sample: more refusals are not said this start`) |
| `op1f_sample` | `sample: the unit's own drops into its sampler so far: <n>` | Logged whenever the stock sampler drop count changes |
| `op1f_sample_restore` | `sample: synth <n>: put back <f> frames from <file>` | Clip restored after boot |
| `op1f_sample_restore` | `sample: synth <n>: not put back (<why>)` | Warning: missing file, file too short, slot no longer on a pack engine, or channel count changed |
| `op1f_sample_restore` | `sample: synth <n>: put back stopped: <what changed>` | Warning: slot changed mid-restore; `dropped` stays `0` |
| `op1f_sample_restore` | `sample: synth <n>: the put-back waits: the disk mode opened` | Restoration pauses and resumes after disk mode closes |
| `op1f_sample_restore` | `sample: synth <n>: the cut is kept no longer: a sound was loaded there` | Previous clip will not be restored on future reboots |

## Limits, in one place

| | |
| --- | --- |
| Valid drop targets | Synth slots `0`–`7` currently playing one of your card's engines. From base 43, also drum slots (`OP1F_PLACE_DRUM` + slot) riding your card's drum engine (base 39 returns `OP1F_BAD_NAME`) |
| Valid `op1f_sample_get` targets | Any synth or drum slot, regardless of active engine |
| Synth sample buffer (`room`) | 264,600 frames stereo, 529,200 frames mono |
| Maximum frames written | `capacity`, the firmware's per-sound frame limit |
| Concurrent drops | 1 system-wide across all packs |
| Request context | `op1f_sample_drop` from your input callback on `OP1F_KEY_THREAD` |
| Read context | `op1f_sample_get` from your frame callback |
| Completion timing | Asynchronous, a few frames after the request |
| Post-boot restoration | Restored roughly 4 seconds after the first frame; returns `OP1F_NOT_NOW` while restoring |
| Marker symbol | `op1f_sample_1` (base 39 or later) |

Base 39 was tested on an OP-1 Field with a test engine that plays its sound's sample pitched across the keyboard. Pressing Drop imported clips from track 1 and (with `8 tracks` loaded) from track 5, including during tape playback. Two requests in the same event returned a ticket followed by `OP1F_BUSY`; a drum slot returned `OP1F_BAD_NAME`; a slot on another engine returned `OP1F_NOT_HERE`; calling from the frame callback returned `OP1F_NOT_NOW`; and a copied sound on the clipboard returned `OP1F_EMPTY`. The clip restored after a reboot, and the stock sampler's Drop key continued working alongside it. Not tested on hardware: an oversized clip, an empty clipboard, a mono sound, or a drop requested while disk mode is open. No example pack in this repository uses these helpers yet.
