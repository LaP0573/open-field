# A drum engine (base 43)

At [level 9](level-9.md) a pack adds a synth engine that rides the unit's `dsynth`. From base 43 a pack can add an engine to the **drum's** engine list too (shift and T1 in the drum's mode, where the unit offers the drum sampler and `dbox`). A drum engine rides the unit's **drum sampler** and makes no sound of its own: under it the drum sampler plays on as always, with its kit, its sample, its keys' points, and the unit saves and loads the kit as it did. What is yours is the engine's name in the list and in the sound's file, and its page on T1, with the keys and knobs offered to it first. A pack that works on the kit (one that cuts the kit's sample into its keys, say) is such an engine.

This is not a level. The level stays 10. Base 43 adds one kind of ask, `OP1F_ASK_DRUM_ENGINE` (12), on a card of level 8 or later, and a mark, `op1f_drum_engine_1` ([below](#the-mark)). From base 47 the base takes up to 128 drum engines of all packs together ([below](#the-ask)); before, one.

The words of the interface are in the header `module/build_r6e_card.h`, the section "Base 43: a drum engine". Where this page and the header disagree, the header is right.

## What the owner meets

- **The drum's engine list** (shift and T1 in the drum's mode) shows your engine's name among the unit's own. The unit sorts the list by name, as it sorts the synth's, so your engine stands where its name falls, not at the end. Its row has no sounds under it.
- **Picked on a drum sound that plays the drum sampler**: the sound keeps its kit (the same kit, the same keys), and T1 shows your page. Until your frame function gives a document with `op1f_page_stand_in(card, ask, document)`, it is the base's blank page with your ask's name, for you to paint on (a document of 0), as for an engine's page.
- **Picked on a drum sound that plays `dbox`**: nothing changes, and the base says a line. Pick the drum sampler (one of its kits) on that sound first, then your engine.
- **Keys and knobs** go to your input function first, as for any page: the four knobs, shift, and the keyboard's keys. What you don't take goes to the unit as it would on the drum sampler's own page: a key plays its drum sound, a knob turns what the unit's page turns.
- **Another screen** (T2 to T4, shift and T1, another mode) takes your page off as any page that stands in, and T1 brings it back at once.
- **The list loads every kit its cursor passes.** Each row the cursor stops on is picked at once: a folder's row loads its first kit, a kit's row that kit. So on the way to your engine's row the list loads the kits of the folders it passes, and the unit loads them one after another, some of them after your pick (0.1 to 2 s on the unit). When the list loaded kits on that sound on the way, the base asks the unit, behind them, for the kit the sound had before: the kit the list was last closed on, or, with none picked since the start, the kit the list opened its cursor on (asked at the list's first pick on that sound, never on a pick by MIDI). The sound ends with its own kit. A kit loaded within about 2.5 s of your pick, or of the load kept before it, keeps the ride. With no kit of the sound known (a sound the list cannot find among its rows, and none picked since the start), the kit the list loaded last stays, and a line says so.
- **Moving the cursor off your engine's row** to a kit or to an engine of the unit's ends the ride at once, as any pick does; to another pack's drum engine it moves the ride there. Coming back to an engine's row from a kit's starts the ride again, with the sound's own kit asked for again. This holds for each of the drum engines in the list.
- **The ride ends** when the owner picks the drum sampler (one of its kits) or `dbox` in the list on that sound, or loads a sound there that does not name your engine. T1 shows the unit's own page again.
- **The sound's file** keeps your engine's name in the base's member `op1f_engine`, as a synth sound that rides a pack's engine does ([level 9](level-9.md)). Loaded again, the sound rides your engine again. Without your pack, or on a stock unit, the same file loads as the drum sampler with its kit and its keys' points: the unit's own members are untouched.
- **`shown(where, how)`** is told when your page comes up and goes: `where` is the drum sound's place, `OP1F_PLACE_DRUM + slot` (8 to 15), `how` is `OP1F_SHOWN_UP`, and 0 when the page leaves the screen.

Each of the eight drum sounds rides one engine or none. Picking it on one drum sound changes no other. Picking another pack's drum engine on a sound that rides one moves the ride, and T1 shows that engine's page.

MIDI's drum engine pick (CC 111) carries 7 bits, so it reaches entries up to 127 only; the list reaches all.

## The ask

```cpp
static const Op1fDrumEngine chop_engine = {{sizeof(Op1fDrumEngine), "chop", 0, chop_shown}};
static const Op1fAsk asks[] = {{OP1F_ASK_DRUM_ENGINE, &chop_engine, sizeof chop_engine}};
```

In a recipe, the card's ask is `{"kind": "drum engine", "name": "chop", "shown": "chop_shown"}` (`shown` may be `null`); `tools/pack_build.py card` writes the table and the word that names the mark.

The table is level 5's head, 28 bytes: `name` 1 to 15 characters of `a`-`z`, `0`-`9`, space, `-` and `_`, never one of the unit's own (`dbox`, `drum`, `drums`, `sampler`, `drum sampler`, `drum_sampler`, `synth`) nor a name the drum's list already shows; `flags` 0; `shown` your function or 0. It names no address of the unit's.

**Up to 128 of them.** From base 47 the base takes up to 128 drum engines of all packs together (before, one). Each is its own row of the drum's engine list, entries 32 to 159. The order is the packs by file name, then each card's asks in order. The first 128 are taken; the others are left aside, and those packs run without them. The log says so: a line each for the first 16 left aside, then one line that counts the rest ([below](#the-lines-the-base-writes)).

A card may ask for several drum engines, each with its own name. Two of one name on one card: the pack tool refuses it. A name the list already shows (the unit's own, or an earlier pack's drum engine) is left aside with a line. Ask for a drum engine only if your pack needs it.

## Beside the other pages

The drum engine's page uses the same place in the base as an engine's page (the engine's entry of the table of screens): an engine's page is the synth's and the drum engine's is the drum's, so the two never stand in one mode. A page of the whole mode (a page you open with `op1f_page_open`, a sequencer's page that stands in for the sequencer's screen) goes over it as over any page that stands in for one screen. The drum's effect page (T3) and LFO page (T4) of a pack are told apart by their screens: each has its own.

## The mark

A pack with an ask of this kind names `op1f_drum_engine_1` (a constant 1), so that a base before 43 leaves it out. A base before 43 that loads a pack without naming the mark leaves the ask aside with its line for kinds it does not know.

## The lines the base writes

| Line | What it means |
| --- | --- |
| `drum: '<name>' of '<pack>' rides the drum sampler, entry <n> of the drum's engine list` | Your engine is in the list, once a start; one line each for the first 16 engines |
| `drum: <k> more ride the drum sampler, entries <a> to <b> of the drum's engine list, from '<x>' to '<y>': not said one by one` | The other engines in the list |
| `drum: the drum engine of '<pack>' (its ask <n>) is left aside: <why>` | Your engine is not in the list: its name is one the list shows or cannot show, the base takes 128 drum engines of packs already, or the unit's catalog has no list of drum engines or no row for `dbox`; one line each for the first 16 |
| `drum: <k> more drum engine ask(s) left aside, not said` | The other asks left aside |
| `drum: '<name>' picked on drum <n>, which plays another engine: pick the drum sampler there first` | Picked on a drum sound that plays `dbox`; nothing changed |
| `drum: drum <n> rides '<name>'` | That drum sound rides your engine now (picked, or loaded from a file that names it) |
| `drum: drum <n> plays the drum sampler's own page again` | The ride on that drum sound ended |
| `drum: drum <n> keeps '<name>' over the kit loaded just after the pick` | A kit the list asked for landed after your pick (within about 2.5 s of it, or of the load kept before it); the ride stays, and your engine's name goes into that kit's sound |
| `drum: drum <n> rides '<name>' with its own kit (<id>), asked again behind the kits the list loaded on the way` | The list loaded kits on that sound on the way to your engine's row: the base asked the unit for the sound's own kit again, after them |
| `drum: drum <n> rides '<name>' over the kit the list loaded last: its own kit is not known` | The same, but no kit of the sound is known: the kit the list loaded last stays |
| `drum: drum <n>'s own kit, as the list opened on it: <id>` | No kit was picked on that sound since the start: the base took the one the list opened its cursor on |
| `cards: '<pack>' asks for a drum engine (its ask <n>) that is left aside: its table is not a head` | The ask points at nothing, or at fewer than 28 bytes |
| `page: '<pack>' stands in for the drum engine's page of drum <n>, its document at 0x...` | Your page went up |

The `drum:` lines come from `../src/main/op1f_drum.cpp` in the log. The lines about picks, rides and kits (picked on another engine, rides, plays the drum sampler's own page again, keeps over the kit, its own kit) are said 32 times at most a start, together.

## A lifted cut dropped into the drum sound

Your engine may drop what the tape has lifted into the drum sound it rides, with the base's [sample helpers](sample.md): `op1f_sample_drop(card, ask, OP1F_PLACE_DRUM + slot)` from your input function (the drop key on your page, key 11), then watch `done` with `op1f_sample_get` in your frame function. The unit does the drum sampler page's own drop in its own turn. It changes one more place of the firmware, the head of the drum's drop job (`0x8f00ba38`, [the change list](changes.md)): a drop no pack asked for goes on there as before.

## A sample your pack wrote itself

A pack that writes into the drum sound's sample itself (veffchop pastes a copied key's sound behind the kit's material) asks the unit to keep it with `op1f_sample_changed(card, ask, OP1F_PLACE_DRUM + slot)`, from its input function only, in an event on the key thread, as a drop. A pack that wrote the sample in its frame function asks at the next such event of its page; from anywhere else the call answers `OP1F_NOT_NOW` and asks nothing of the unit. In the unit's turn the base marks that drum sound changed, as the drum's own drop does after its import, and the unit keeps the sample as it keeps a dropped cut. It answers a ticket (watch `done` with `op1f_sample_get`; `answer` 0 when marked) or a refusal: `OP1F_NOT_NOW`, `OP1F_BAD_NAME`, `OP1F_NOT_HERE`, `OP1F_BUSY`, `OP1F_FAILED`, as a drop's. The log says `sample: mark <t> into drum <n> for '<name>': queued` and `sample: mark <t>: drum <n> marked changed after <k> frame(s): the unit keeps its sample`.

## What the base reads and changes of the firmware

Two places of the firmware are changed: the entry of the drum's engine pick, the function the drum's engine list and MIDI call with the id picked and the drum sound ([the change list](changes.md), `0x8d4eb160`), and the head of the drum's drop job ([above](#a-lifted-cut-dropped-into-the-drum-sound)). A pick of your engine on a sound that plays the drum sampler goes no further: the firmware makes no pick, and the sound stays as it was; when the list loaded kits on the way, the base calls the firmware's pick itself once more, with the sound's own kit. Every other pick goes on to the firmware's function as before, after the base has ended the ride. The base notes the kit of every pick (its id: 0 or below), and takes it as the sound's own while the list is closed (a frame that shows another screen than the list, 45). The base adds your engine's row to the catalog's `drum_types` when it reads the catalog, as it adds a synth engine's to `synth_types` (the place it already had for level 9), and leaves it out of the catalog it writes back. The member `op1f_engine` of a drum sound is kept by the base's values unit, which already reads and writes the base's members in the drum's files. It reads the drum sound the owner sees, the engine type each drum sound plays and the screen shown, and calls, once, the drum's own function that answers the screen of an engine type, and, at the list's first pick after a start, the one that answers the row the list opens its cursor on for a sound ([the firmware's functions](firmware-interfaces.md)).
