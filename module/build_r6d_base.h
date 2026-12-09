// Made for OS 1.7.3 from this source's OS 1.7.0 form; every address the code uses is 1.7.3's; an address in a comment that the code does not use may still be 1.7.0's.
// Step R6d, base 30 (the release's base): what the units of the base share among themselves at level 10, beside level
// 9's names. It adds to module/build_r6_base.h (base 29's), which stands as it is, and includes it. Nothing here is a
// pack's to call but the two names at its end, which the header for packs words the same way (a pack's header and
// this one may both be included: the declarations are the same).
//
// Level 10 adds one helper for packs, op1f_param_heard, and its mark op1f_level_10, both in the effects unit's sibling
// (module/build_r6d_effects.cpp), which holds level 8's helpers and their table of kinds; the engines unit's sibling
// (module/build_r6d_engines.cpp) answers it for an ask of kind 8 through op1f_engines_param_heard below. The value as
// heard is kept by the audio thread where the base already maps a block's knob words into a pack's numbers: an engine's
// render of a voice, an effect's call at a place of the unit's (never a run inside a pack's own sound work).

#ifndef OP1F_BUILD_R6D_BASE_H
#define OP1F_BUILD_R6D_BASE_H

#include "build_r6_base.h"

// ---- from the engines unit, for level 10's helper ----

// For an ask of kind OP1F_ASK_ENGINE of the card at `card_slot`: what op1f_param_heard answers, `place` a synth slot.
// The value `index` as the slot's voices last rendered it (its LFOs and any pack's offsets applied), or the value as
// set (op1f_engines_param_get's) where no voice of the slot rendered in the last few blocks. Answers as
// op1f_engines_param_get: 0, OP1F_ENGINE_NOT_MINE, OP1F_BAD_NAME, OP1F_NOT_HERE. It takes no mask and calls nothing.
extern "C" int op1f_engines_param_heard(unsigned card_slot, unsigned ask, unsigned place, unsigned index, int* out) OP1F_NAMED("op1f_engines_param_heard");

// ---- for packs (as the header for packs words them) ----

// Level 10. The value `index` (0 to count - 1) of this pack's effect or engine (its ask `ask`) at `place` as the sound
// plays it now, in the pack's own numbers, into `out`: the value the audio last used, with the unit's LFOs (and any
// pack's offsets on the unit's knob words) applied, where op1f_param_get answers the value as set. Where the place has
// not played in the last few blocks (no voice of a synth sound for an engine; for an effect, its sound not the one that
// plays), it answers the value as set, as op1f_param_get does. Answers 0, or less than 0: OP1F_NOT_HERE, OP1F_BAD_NAME,
// OP1F_NOT_NOW, as op1f_param_get. From the frame function and the input function. A page that shows its values draws
// these, and turns them with op1f_param_set.
extern "C" int op1f_param_heard(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out) OP1F_NAMED("op1f_param_heard");

// The mark of a base of level 10 (a constant 10): a pack that calls op1f_param_heard names it.
extern "C" const unsigned op1f_level_10 OP1F_NAMED("op1f_level_10");

// ---- R22 (base 44): hosted pages, for packs (as module/build_r6e_card.h words them, "Base 44: hosted pages") ----

extern "C" int op1f_rack_place(const Op1fCard* card, unsigned which, unsigned place, const char* kept) OP1F_NAMED("op1f_rack_place");
extern "C" int op1f_rack_kept(const Op1fCard* card, unsigned which, char* out, unsigned room) OP1F_NAMED("op1f_rack_kept");
extern "C" int op1f_rack_page(const Op1fCard* card, unsigned ask, unsigned which, int* words) OP1F_NAMED("op1f_rack_page");
extern "C" const unsigned op1f_hosted_1 OP1F_NAMED("op1f_hosted_1");
// Base 57: the hosted page anywhere ("Base 57: a hosted page anywhere").
extern "C" int op1f_rack_page_show(const Op1fCard* card, unsigned which, int* words) OP1F_NAMED("op1f_rack_page_show");
extern "C" const unsigned op1f_hosted_2 OP1F_NAMED("op1f_hosted_2");

// ---- R22 (base 44): hosted pages, from the effects unit for the cards unit and the values unit ----

// The hosted page for `place`, the place on the screen: 1 and `out` filled while a host wants it there (its
// op1f_rack_page at this frame or the one before, for that place, which still rides the host's layer, the instance
// current and ready); 0 otherwise. `out->slot` and `out->ask` are the effect's card and ask; `out->where` the place its
// pack is told (OP1F_PLACE_HOSTED + n for an effect that declares wagons, the lent place in the fallback, else
// OP1F_PLACE_HOSTED + which); `out->how` OP1F_SHOWN_OFF while the host's last run of it was off, with OP1F_STAND_OVER
// while it is switched off for its cost (an instance whose memory was refused is not ready: no page). The display
// thread (the cards unit's choice of the page); it says no line and calls nothing of a pack's.
extern "C" int op1f_effects_hosted(unsigned place, Op1fStanding* out) OP1F_NAMED("op1f_effects_hosted");

// The hosted page came on the screen (1) or left it (0): the cards unit says it where it tells the effect's `shown`
// (which it tells itself, with op1f_effects_hosted's `where`). While it is up, op1f_rack_page answers
// OP1F_HOSTED_PAGE_UP and op1f_param_set reaches the page's words. The display thread.
extern "C" void op1f_effects_hosted_up(unsigned up) OP1F_NAMED("op1f_effects_hosted_up");

// A knob's turn that no pack took while the hosted page is up: knob `knob` (0 blue to 3 red), `turn` as an
// Op1fInput's (1024 a step). Noted under a mask and moved at the next frame (op1f_effects_frame, or the host's
// op1f_rack_page first) as the unit's knob of the effect the pack's stands on: inside that knob's row, a 128th of the
// row a step; the word's bit then in the host's mask. Answers 1 when noted (the page up, the knob one of the effect's
// values that does not stand fixed), 0 when not (drop it all the same: it is never the unit's while the page is up).
// Any thread, the key thread's input among them; it says no line and calls nothing.
extern "C" int op1f_effects_hosted_turn(unsigned knob, int turn) OP1F_NAMED("op1f_effects_hosted_turn");

// Base 57: the hosted page anywhere (op1f_rack_page_show). 1 and `out` filled as op1f_effects_hosted fills it, and
// `*host` the host's slot, while a host wants it (its call at this frame or the one before, the instance current,
// ready and of an effect that declares wagons); 0 otherwise. The display thread (the cards unit, before its page work);
// no line, nothing of a pack's called. The other way, the cards unit's op1f_cards_hosted_stands(host) (weak in the
// effects unit): bit 0 the host's page is open in this mode (shown, right under the hosted page, or asked and not yet
// taken), bit 1 the hosted page stands in the pages of the mode, bit 2 it is the page on the screen. The display thread.
extern "C" int op1f_effects_hosted_show(Op1fStanding* out, unsigned* host) OP1F_NAMED("op1f_effects_hosted_show");

// For the values unit: op1f_value_get and op1f_value_set with `where` OP1F_KEEP_HOSTED (16), `which` the instance's
// number, handed here whole (the card and the caller's thread held here, as the values unit holds them): the answers
// are the two helpers', OP1F_BAD_NAME for no instance `which` of a declared effect of the card. The display thread.
extern "C" int op1f_effects_hosted_get(const Op1fCard* card, unsigned which, const char* key, char* out, unsigned room) OP1F_NAMED("op1f_effects_hosted_get");
extern "C" int op1f_effects_hosted_set(const Op1fCard* card, unsigned which, const char* key, const char* text) OP1F_NAMED("op1f_effects_hosted_set");
// ---- base 47: an LFO layer's wave (module/build_r6e_card.h, "Base 47") ----
//
// The LFO unit (module/build_r11_lfos.cpp) holds the waves; the effects unit fills a block at its two call points and
// calls op1f_lfos_wave_run; the LFO unit asks the engines unit for a pack engine's part. Each name a unit may be linked
// without is weak, as R11's are: its user reads the address as 0 and does as base 46 did. op1f_lfos_waves is in
// module/build_r5_base.h, beside op1f_effects_registered.

// Base 47's words, named here where the header for packs is not read (the units read base 29's header). The same
// layout as that header's: the sizes are held below.
#ifndef OP1F_BUILD_R6E_CARD_H
enum { OP1F_LFO_WAVE_BYTES = 36, OP1F_WAVE_BYTES = 184, OP1F_WAVE_CYCLES_MOST = 8000 };
struct Op1fWaveBlock;
struct Op1fLfoWave {
    Op1fKindHead head;
    void (*wave)(Op1fWaveBlock* now);
    unsigned cycles;
};
struct Op1fWaveBlock {
    unsigned bytes, place, frames, period;
    unsigned playing, fresh, blocks, on;
    unsigned effect_count;
    int effect_values[4], effect_low[4], effect_high[4];
    unsigned engine_count;
    int engine_values[8], engine_low[8], engine_high[8];
};
#endif
static_assert(sizeof(Op1fLfoWave) == 36 && sizeof(Op1fWaveBlock) == 184, "an LFO layer with a wave is 36 bytes, its block 184, at base 47");

// From the LFO unit. A place's byte: the layer's number + 1 while the place (0 to 15) rides a layer with a wave, else 0.
// The key thread and the display thread write it, right after the place's ride; the audio thread reads it.
extern "C" volatile unsigned char op1f_lfos_wave_ride[16] OP1F_NAMED("op1f_lfos_wave_ride") __attribute__((weak));

// From the LFO unit, on the audio thread: the wave of the layer `b->place` rides called on the block, the effect's
// part filled by the caller. Answers 1 when it was called (the values written held to their ranges), 0 when not (the
// place rides no wave, or the wave is switched off): the block is then as handed.
extern "C" int op1f_lfos_wave_run(Op1fWaveBlock* b) OP1F_NAMED("op1f_lfos_wave_run") __attribute__((weak));

// From the effects unit: the instrument's blocks since the start, [0] the synth's, [1] the drum's. The audio thread
// counts them, once a block, where the instrument's effect stage ends.
extern "C" volatile unsigned op1f_effects_wave_ticks[2] OP1F_NAMED("op1f_effects_wave_ticks") __attribute__((weak));

// From the engines unit, on the audio thread, for a synth slot (0 to 7). wave_in fills the block's engine part (its
// count 0 when the slot plays no pack engine it can hand); wave_out takes what the wave wrote, for the next block's
// render. The LFO unit calls them only when their address is not 0.
extern "C" void op1f_engines_wave_in(unsigned slot, Op1fWaveBlock* b) OP1F_NAMED("op1f_engines_wave_in") __attribute__((weak));
extern "C" void op1f_engines_wave_out(unsigned slot, const Op1fWaveBlock* b) OP1F_NAMED("op1f_engines_wave_out") __attribute__((weak));

#endif
