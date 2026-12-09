# Example pack: duet

The example of the base's extra sounds (base 59 on, see [the base](../../docs/base.md)): a pack plays notes on up to four more sounds beside the one the unit is on. duet listens to the notes (the notes heard of [level 5](../../docs/level-5.md)) and, while the unit is on the synth, doubles each note on two other sounds. It does not patch the firmware or reference any firmware addresses.

**To hear it**: with `duet.pack` and `base.pack` in `packs`, open the synth and play a key. You hear three things at once: the sound you are on, the same note an octave lower on the next synth sound (sound 3 when you are on sound 2, sound 1 after sound 8), and a hit of the drum's first sound on its first key. Let the key go and its octave ends with it, and the drum's hit too unless another key still holds it. On the drum, a key you play starts nothing and ends nothing. Change sound while you hold a key, on the synth or onto the drum, and the unit's own note ends; its extras end with it. There is no page, no key and no setting: it is on while it is installed. Remove `duet.pack` to switch it off.

What it shows of the interface:

- The part's names declared as weak names, checked at the first frame. On a base without the extra sounds the mark `op1f_extra_1` is 0: duet writes one line and plays nothing.
- Joining with `op1f_extra_join` from the frame function, every frame until it answers 1.
- `op1f_extra_note_on` and `op1f_extra_note_off` called from the notes heard, which can come on the audio thread. That function calls no other helper of the base, writes no line and waits for nothing. Notes come on several threads, so it marks a note in its table before sending the note on, and looks at the table again after sending the drum's note off.
- A note off sent where its note on went: a small table by note number keeps the sound each double went to, so the doubles end on the sounds they began on.
- The notes heard do not say when the unit changes sound under a held key: that key comes up with no note at all on the drum, and on another synth sound with that sound's own octave in its number. So the table also keeps the sound each note began on, and the frame function ends the doubles of every note begun on a sound the unit has left. It clears the table's byte inside a short section of `op1f_mask`, so that no note call comes between, and sends the note offs after it.
- The lost notes read back with `op1f_extra_lost` and written to the log in words, for example `duet: note 48 on synth sound 4 was refused: every extra is taken`.
- How many extras are free, read from `op1f_extra_state()`: one line when it changes, one a second at most.

Limits to know before you write a pack on this:

- Four extras at once, and duet uses two of them. A note for a fifth sound takes an extra that is idle or only rings out; while all four extras still hold notes it is refused, and the pack is told so.
- When the unit is short of time the base lets the extras' notes go first, so that the sound you play is never touched. Each such note is told back to the pack through `op1f_extra_lost`.
- An extra plays its sound's own stock effect and LFO. A pack's effect on that sound plays dry there.
- The extras' notes go to no other pack and do not go out over MIDI.
- Two notes held share the drum's one hit: it ends when the last of them ends.
- A synth sound set to the AMP engine plays no notes; the base refuses those and duet writes the line.

| File | Purpose |
| --- | --- |
| `recipe.json` | Pack name, version, source files, and card: level 5, frame callback `duet_frame`, no input, no folder, and one `ask` of the kind `notes` with its callback `duet_note` |
| `duet.cpp` | The notes callback (begins and ends the doubles), and the frame callback (checks for the part, joins, writes the lines) |
| `duet_card.s` | Pack card and `ask`, generated from `recipe.json` by `tools/pack_build.py card` (do not edit) |

It calls the base helpers `op1f_extra_join`, `op1f_extra_note_on`, `op1f_extra_note_off`, `op1f_extra_lost`, `op1f_extra_state`, `op1f_mask`, `op1f_unmask` and `op1f_log`, and requires the `op1f_level_5` capability symbol. The extra sounds' names are optional: the pack loads on any base of level 5.

Build it from the repository root into a new output file (the tool will not overwrite existing files):

```bash
python -I tools/pack_build.py build3 --recipe examples/duet/recipe.json --profile profiles/op1f-1.7.3.json --out out/duet.pack
```

`python -I tools/build_all.py` also builds it into `out/examples/` and verifies it against the expected size and SHA-256 in `packs/built.json`.
