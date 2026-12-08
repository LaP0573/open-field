// Base 65: the unit's own LFO reaches more values. This unit is the audio thread's side: the four applies' wrapper
// (value, element, velocity, random), the converter's gate, and the pack's mark (op1f_lfo_more_call). The entries are
// in module/build_b65_lfo_more.s; the firmware's words and the one fit test are module/build_b65_lfo_more.h's; the
// choices are the more unit's (module/build_b64_more.cpp: op1f_more_lfo_get, op1f_more_lfo_move); the LFO page's knob,
// tap, name and frame are module/build_b65_lfo_walk.cpp's.
//
// How a choice plays. A stage applies an LFO once a block for each place it moves (each voice's engine, the effect),
// with the slot's block of LFO words and its class. When the place's choice fits that call (the kind of the apply, the
// destination the choice's part, the stock word at the target's last single lane, the part riding more than the
// choice's index more values, the class the part's and of the place's instrument), the wrapper arms the gate with the
// address of the last lane's scratch word and calls the firmware's apply once, as it always is called: the apply moves
// its own phase, draws its random numbers, and makes its one call of the converter. That call, for the awaited word,
// is recorded and not made: the word stays as the knob set it, so the stage renders or processes the stock parameter
// unmoved, and the apply's 16-bit move is handed to the more unit for the chosen value, which its next hand adds as
// move * (high - low) >> 15. The gate is emptied when the apply returns, recorded or not (a stock engine whose lane
// moves without the converter records nothing, and moves its lane as before). Every other call is the firmware's
// alone: no choice, a choice that does not fit, classes 1 and 4 (the envelope, the drum's fixed row), a mark of
// OP1F_LFO_MORE_NOT_THE_PLACES.
//
// The mark. A pack that calls an apply itself (an LFO of its own, or the place's words swapped for another's) says
// first, on the audio thread, whose call the next one with that block is: {place, block, choice}, taken by that call,
// replaced by the next mark. A call whose block is not the mark's leaves it.
//
// The threads. Everything here runs on the audio thread, where the stages apply; the converter's entry also runs on the
// key thread (the LFO and the effect pages' knobs) and there finds the gate at rest, as the audio thread arms and
// empties it within one apply. Nothing here says a line, waits, or divides.

#include "build_b65_lfo_more.h"

typedef unsigned int u32;

// The gate, in module/build_b65_lfo_more.s: [0] the address of the word awaited while armed (0 at rest), [1] the
// move recorded (signed), [2] 1 when a call was recorded. Its entry empties [0] itself at the call it records.
extern "C" volatile u32 op1f_lfo_gate[3] OP1F_NAMED("op1f_lfo_gate");

// The mark of a base whose LFO page reaches more values.
const unsigned op1f_more_2 = 1;

// ---------------------------------------------------------------- the mark

static const void* volatile mark_block;                // 0: no mark
static volatile u32 mark_place, mark_choice;

extern "C" void op1f_lfo_more_call(unsigned place, const void* block, unsigned choice) {
    mark_block = 0;                                     // never a mark of one call's block with another's words
    mark_place = place;
    mark_choice = choice;
    mark_block = block;
}

// ---------------------------------------------------------------- the applies' wrapper

typedef u32 (*ApplyFn)(void* object, const void* block, u32 cls);

// Whether `cls` is a stage of the choice's part on the place's instrument: the engine at a synth voice (0) or a drum
// voice (3), the effect at the synth's (2) or the drum's (5).
static inline int class_reaches(u32 cls, u32 choice, u32 place) {
    u32 host = op1f_lfo_host(place);
    if (choice >= (u32)OP1F_LFO_MORE_ENGINE && choice < (u32)OP1F_LFO_MORE_EFFECT)
        return cls == (host ? (u32)OP1F_LFO_CLASS_DRUM_VOICE : (u32)OP1F_LFO_CLASS_SYNTH_VOICE);
    if (choice >= (u32)OP1F_LFO_MORE_EFFECT && choice <= (u32)OP1F_LFO_MORE_LAST)
        return cls == (host ? (u32)OP1F_LFO_CLASS_DRUM_FX : (u32)OP1F_LFO_CLASS_SYNTH_FX);
    return 0;
}

// From the four entries: `kind` the apply's (1 value, 3 element, 5 velocity, 2 random), `room` its trampoline, the
// rest the apply's own arguments. Calls the apply once and answers its answer.
extern "C" u32 op1f_lfo_more_apply(u32 kind, void* room, void* object, const void* block, u32 cls) OP1F_NAMED("op1f_lfo_more_apply");
extern "C" u32 op1f_lfo_more_apply(u32 kind, void* room, void* object, const void* block, u32 cls) {
    ApplyFn stock = (ApplyFn)room;
    u32 place, choice;
    if (block != 0 && mark_block == block) {            // the pack's mark, for this call
        place = mark_place;
        choice = mark_choice;
        mark_block = 0;
        if (choice == (u32)OP1F_LFO_MORE_NOT_THE_PLACES) return stock(object, block, cls);
    } else {
        place = op1f_lfo_place_of_block(block);
        if (place >= (u32)OP1F_LFO_PLACES) return stock(object, block, cls);
        choice = op1f_more_lfo_get(place);
    }
    u32 which = 0, index = 0;
    if (choice == 0 || place >= (u32)OP1F_LFO_PLACES || !class_reaches(cls, choice, place) ||
        !op1f_lfo_fits(place, choice, kind, (const unsigned*)block, &which, &index))
        return stock(object, block, cls);
    u32 lane = op1f_lfo_last_lane(op1f_lfo_eight(place, which));
    op1f_lfo_gate[1] = 0;
    op1f_lfo_gate[2] = 0;
    op1f_lfo_gate[0] = OP1F_LFO_SCRATCH + 4u * lane;    // armed last
    u32 answer = stock(object, block, cls);
    op1f_lfo_gate[0] = 0;                               // emptied, whether or not the converter was called
    if (op1f_lfo_gate[2] != 0) op1f_more_lfo_move(place, which, block, index, (int)op1f_lfo_gate[1]);
    return answer;
}
