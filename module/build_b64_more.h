// Base 65: the more values unit's names for the base's other units (module/build_b64_more.cpp; the unit came with base
// 65, its files keep the name build_b64_more). Nothing here is a pack's to call: the pack's side is the card header's
// sections "Base 65: more values" and "Base 65: the unit's LFO reaches more values" (module/build_r6e_card.h).
//
// A place: 0 to 7 a synth sound's slot, 8 to 15 a drum sound's (OP1F_PLACE_DRUM + slot), 16 the master
// (OP1F_PLACE_MASTER). `which`: OP1F_MORE_ENGINE (0) the place's engine (a synth slot's pack engine, a drum slot's drum
// engine that sounds), OP1F_MORE_EFFECT (1) its effect. The engine only at 0 to 15; the master has an effect alone. A
// call for any other place or `which` does nothing and answers 0.
//
// The threads. op1f_more_ride, op1f_more_member_text, op1f_more_member_taken and op1f_more_frame on the display thread;
// op1f_more_hand, op1f_more_wave_in and op1f_more_wave_out on the audio thread. The display thread writes a place's set
// values one word at a time, and its ride (table, count) with the table written last and cleared first when it
// changes: a hand finds either the old ride, none (and hands the short block for that block), or the new one.
//
// The ticks. `tick` is the instrument's count of blocks the effects unit keeps, op1f_effects_wave_ticks[host] (host 0
// for places 0 to 7, 1 for places 8 to 16), as each user reads it now:
//   op1f_more_hand, which 0   at the voice's render, as module/build_r6d_engines.cpp's wave_render reads it
//   op1f_more_hand, which 1   at the effect's `process`, as the effects unit's wave_wrap reads it
//   op1f_more_wave_in         the wave block's `blocks`
// A wave's move (a value op1f_more_wave_out finds other than as op1f_more_wave_in handed it) lasts one block, keyed as
// the engines unit keys its moves on renders:
//   which 1 (effect)  the hands whose tick is the wave's: the `process` later in the same block. A wave called after
//                     the process (op1f_effects_after, the effect off) plays nowhere, as the knob values' moves do
//                     there, unless a later hand of that block (an effect's tails) passes the same tick
//   which 0 (engine)  the hands whose tick is the last hand's tick + 1 (when the wave was called): the renders of the
//                     next block, every voice of it; a wave called before this block's renders (the tick counted
//                     already) reaches this block's. A place none of whose voices rendered in the block before the
//                     wave gets no move from it
// The tick ends the move: a block later no hand matches it, whether the wave was called again or not.

#ifndef OP1F_BUILD_B64_MORE_H
#define OP1F_BUILD_B64_MORE_H

#include "build_r6e_card.h"

// Weak as base 47's names are (module/build_r6d_base.h): a unit linked without this one reads the address as 0.
#if defined(OP1F_HOST) && defined(_MSC_VER)
#define OP1F_MORE_WEAK
#else
#define OP1F_MORE_WEAK __attribute__((weak))
#endif

enum { OP1F_MORE_PICKED = 1, OP1F_MORE_LOADED = 2 };
enum { OP1F_MORE_ENGINE = 0, OP1F_MORE_EFFECT = 1, OP1F_MORE_PLACES = 17 };

// The display thread: what the place rides now, of that kind. `table` the ask's table (it begins with Op1fKindHead: an
// Op1fEngine at a synth slot, an Op1fDrumVoices at a drum slot, an Op1fEffect for which 1), or 0 when the place rides
// no pack engine or effect of that kind (the unit's own, or one whose pack is away). The table's tail is checked at its
// first sight (one line when it breaks a rule: the table is then used without more values); a table with none, or a
// table of a page alone, has none, with no line.
//   OP1F_MORE_PICKED  the owner picked it: its more values at their starts, the place's member part replaced (a kept
//                     part of a pack that is away dropped too), and the new member text handed to the values unit
//                     (op1f_keeps_more_set below)
//   OP1F_MORE_LOADED  a sound was put on the place (a load, the start): the kept part of the table's name if there is
//                     one (each whole number held to its value's range, a value the list does not hold or that is not
//                     a whole number at its start), else the starts. With `table` 0 the kept part stays as it was
//                     loaded and is written back so. Told after op1f_more_member_taken (the values unit hands the
//                     member first). A LOADED of the table the part rides with no member taken since its last ride
//                     (a ride told twice, a start's second read) keeps the values as they are
// Any ride ends the wait of a member taken (op1f_more_member_taken): the member text is the ride's again.
extern "C" void op1f_more_ride(unsigned place, unsigned which, const void* table, unsigned how) OP1F_NAMED("op1f_more_ride") OP1F_MORE_WEAK;

// The audio thread, at an engine's render (each voice) or an effect's `process`: when the place rides `table` with
// more values, `out` (room for OP1F_MORE_MOST) takes the values as set with this tick's move (held to range), the
// values are kept as heard (op1f_more_heard), and the count is answered; else 0 and `out` untouched. The block with
// more values (Op1fVoiceBlockMore and its kin) is handed only when this answers more than 0.
extern "C" unsigned op1f_more_hand(unsigned place, unsigned which, const void* table, unsigned tick, int* out) OP1F_NAMED("op1f_more_hand") OP1F_MORE_WEAK;

// The audio thread, around an LFO layer's wave (places 0 to 15). wave_in: the count of the place's more values of that
// kind (0 when none), and `values`, `low`, `high` (room for OP1F_MORE_MOST each) filled: the values as set, which are
// the values this block's hand worked out before its move (only the display thread writes them, never inside an audio
// block). wave_out, after the wave, `values` as the wave left them (held to range here too): what differs from what
// wave_in handed is kept as a move for one block (the ticks above); nothing else is. A wave_in with no wave_out after
// it leaves no move.
extern "C" unsigned op1f_more_wave_in(unsigned place, unsigned which, unsigned tick, int* values, int* low, int* high) OP1F_NAMED("op1f_more_wave_in") OP1F_MORE_WEAK;
extern "C" void op1f_more_wave_out(unsigned place, unsigned which, const int* values) OP1F_NAMED("op1f_more_wave_out") OP1F_MORE_WEAK;

// The display thread: the JSON text of the base's member "op1f_more" for the place now, zero ended, at most about 1,790
// bytes: {"engine": {"name": "...", "values": [...], "lfo": n}, "effect": {...}}, each part there only while present
// (the ride's values, or a kept part of a pack that is away or of a member taken whose ride is not told yet, written
// back as it was loaded; a member of it that was not a whole number is written as null, which is taken at its start as
// the member was). "lfo" (base 65) only in the part the place's own LFO moves (op1f_more_lfo_set below: n the more
// value's number), or in a kept part that had it. Answers its bytes (the zero not counted), 0 when there is no part,
// OP1F_TOO_LARGE when `room` is short.
extern "C" int op1f_more_member_text(unsigned place, char* out, unsigned room) OP1F_NAMED("op1f_more_member_text") OP1F_MORE_WEAK;

// The display thread: a loaded member's text (0 when the sound's file holds none) taken as the place's kept parts
// (name, at most OP1F_MORE_MOST values and an "lfo" each; the master's engine part left out). A part whose ride has the
// kept part's name takes its values at once; any other part waits for its unit's next op1f_more_ride (its LOADED for
// the load), its member text the kept part's until then (or none), never the values of the ride before the load. A
// member write owed for the place (op1f_more_set, OP1F_NOT_NOW) is dropped. Base 65: the place's LFO choice is dropped,
// and a part's "lfo" (a whole number below the ride's count) becomes the choice when its values are taken. A text that
// is not in order is taken as no part, with a line.
extern "C" void op1f_more_member_taken(unsigned place, const char* text) OP1F_NAMED("op1f_more_member_taken") OP1F_MORE_WEAK;

// The display thread, once a frame, after the frame's op1f_more_member_taken (the values unit calls it at the end of
// its frame): a value as heard too old to be heard marked so (as the effects unit's heard_expire), and the member of
// each place owed handed to the values unit, once: its values set since the last frame (however many), or a text it
// answered OP1F_NOT_NOW to.
extern "C" void op1f_more_frame() OP1F_NAMED("op1f_more_frame") OP1F_MORE_WEAK;

// From the values unit (module/build_r6b_keeps.cpp), the display thread: the place's member "op1f_more" set to `text`,
// or taken away (`text` 0), written at the unit's next save of the sound and kept in the store (the master's in the
// store alone), as op1f_keeps_engine_set. Answers as it: 0, OP1F_BAD_VALUE, OP1F_TOO_LARGE, OP1F_NOT_NOW (handed again
// at the next frame), OP1F_BAD_NAME. This unit calls it at a pick, and from op1f_more_frame for a place whose values
// op1f_more_set changed; away, it is not called.
extern "C" int op1f_keeps_more_set(unsigned place, const char* text) OP1F_NAMED("op1f_keeps_more_set") OP1F_MORE_WEAK;

// Base 65: the unit's own LFO (the LFO page, T4) on a more value. The choice of places 0 to 15 (the master has no such
// LFO): 0 none; OP1F_LFO_MORE_ENGINE + index a more value of the place's engine (a synth slot's pack engine, a drum
// slot's drum engine that sounds), OP1F_LFO_MORE_EFFECT + index one of its effect. The constants are the card header's
// (section "Base 65: the unit's LFO reaches more values"): OP1F_LFO_MORE_ENGINE 1, OP1F_LFO_MORE_EFFECT 65,
// OP1F_LFO_MORE_LAST 128, OP1F_LFO_MORE_NOT_THE_PLACES 255. One part of a place at a time. Kept with the sound as the
// part's "lfo" (op1f_more_member_text); dropped when its part's ride changes (a pick, a ride of another table, a load).
//
// Any thread: the place's choice (0 none). One word read.
extern "C" unsigned op1f_more_lfo_get(unsigned place);
// Key or display thread: the place's choice set (0 drops it): answers 0, or OP1F_BAD_VALUE when the choice is not one of
// the place's ride now (the part rides no table, or index >= its count) or the place is not 0..15. Setting one part's
// choice clears the other part's. The member is owed (handed to the values unit at the next frame, as op1f_more_set's
// changes are): the owed bit is set under the mask, since the key thread may call it.
extern "C" int op1f_more_lfo_set(unsigned place, unsigned choice);
// Any thread: the count of more values the place's part rides now (which: OP1F_MORE_ENGINE/EFFECT), 0 when none, and
// their declarations (name, low, high, start) into *values when not 0.
extern "C" unsigned op1f_more_lfo_count(unsigned place, unsigned which, const Op1fParam** values);
// Audio thread: one LFO's move of a more value, from the apply wrapper: `source` the LFO's block (stock's slot block, or
// a pack's own LFO's), `move16` the apply's output. Kept per part, up to 4 sources (a source's newer move replaces its
// older; a fifth source replaces the oldest), and taken whole by the part's next op1f_more_hand, which adds each
// source's offset move16 * (high - low) >> 15 to its index's value (after the wave's move), holds the value to range,
// and clears the part's LFO moves. Each voice's apply comes right before that voice's render, and the effect's apply right
// before the effect's process, so the next hand is the one the move is for. No tick is used: the effects
// unit's tick counts only while an LFO layer is registered.
extern "C" void op1f_more_lfo_move(unsigned place, unsigned which, const void* source, unsigned index, int move16);
// Key or display thread: the place's choice dropped only while it still holds `choice` (one set since the caller read
// it is kept), compared and cleared under the mask; the member owed. Answers 1 when dropped, else 0.
extern "C" int op1f_more_lfo_drop(unsigned place, unsigned choice);
// Weak, from build_b65_lfo_more.cpp: called at the start of op1f_more_frame (display thread).
extern "C" void op1f_lfo_more_frame() OP1F_MORE_WEAK;
// Weak, from build_b65_lfo_walk.cpp, any thread (op1f_lfo_more_set, from a pack's frame or input function): 1 when
// `choice` (not 0) fits the place's own LFO now (op1f_lfo_fits on the slot's kind and words, module/build_b65_lfo_more.h),
// else 0. It reads words alone and says no line.
extern "C" int op1f_lfo_more_fits_now(unsigned place, unsigned choice) OP1F_MORE_WEAK;

#endif
