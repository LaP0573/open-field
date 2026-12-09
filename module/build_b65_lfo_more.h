// Base 65: the unit's own LFO reaches more values. What module/build_b65_lfo_more.cpp (the applies' and the converter's
// heads, the pack's mark) and module/build_b65_lfo_walk.cpp (the LFO page's red knob and red tap, the name, the frame)
// share: the firmware's words they read, and the one test of whether a place's choice fits its LFO now.
//
// A place: 0 to 7 a synth sound's slot, 8 to 15 a drum sound's (8 + slot). A choice: 0 none, OP1F_LFO_MORE_ENGINE +
// index a more value of the place's engine, OP1F_LFO_MORE_EFFECT + index of its effect (module/build_b64_more.h).
//
// The firmware's side, as read in OS 1.7.3 (the addresses are the interface; how they were found: docs/methods.md):
//   the LFO's kind of a slot      a word for each slot: 0 tremolo, 1 value, 2 random, 3 element, 4 midi, 5 velocity
//   the LFO's block of a slot     the slot's eight LFO words (32 bytes a slot); word 2 the destination, word 3 the
//                                 parameter of the value, element and velocity kinds, word 7 the random kind's
//   the destination               value: word 2's high half >> 12; random, element, velocity: >> 11; 0 the engine,
//                                 2 the effect (1 the envelope, 3 the voice's pitch and level: never a more value)
//   the engine and effect types   a word for each slot; a byte for each type says whether the target has eight
//                                 parameters (else four: every effect has four)
//   the last lane                 value, element, velocity: word 3's high half >> 11 (eight parameters) or >> 12
//                                 (four) is 7 or 3; random: n = (word 7's high half * 10) >> 15 is 7 (eight), or 6
//                                 or 7 (four, both lane 3); n 8 is "all", four lanes at once, never a choice
//   the scratch                   the eight words an apply moves and the render or process then reads, the same for
//                                 the engine, the drum engine and the effect: lane k is its word k
//   the page                      the screen shown (32 value, 33 random, 34 element, 36 velocity), the mode (0
//                                 synth, 1 drum), the slot the page shows for each
// The stages' classes, the apply's third argument: 0 a synth voice (its engine), 1 the synth's envelope, 2 the synth's
// effect, 3 a drum voice (its engine), 4 the drum's fixed row, 5 the drum's effect. The engine is reached only at 0 and
// 3 with destination 0, the effect only at 2 and 5 with destination 2; 1 and 4 never carry a choice.

#ifndef OP1F_BUILD_B65_LFO_MORE_H
#define OP1F_BUILD_B65_LFO_MORE_H

#include "build_b64_more.h"

#ifndef OP1F_LFO_RD32
#define OP1F_LFO_RD32(a) (*(volatile unsigned*)(a))
#define OP1F_LFO_RD8(a) (*(volatile unsigned char*)(a))
#endif

enum {
    OP1F_LFO_KIND_VALUE = 1, OP1F_LFO_KIND_RANDOM = 2, OP1F_LFO_KIND_ELEMENT = 3, OP1F_LFO_KIND_VELOCITY = 5,
    OP1F_LFO_DEST_ENGINE = 0, OP1F_LFO_DEST_EFFECT = 2, OP1F_LFO_DEST_NONE = 255,
    OP1F_LFO_CLASS_SYNTH_VOICE = 0, OP1F_LFO_CLASS_SYNTH_FX = 2, OP1F_LFO_CLASS_DRUM_VOICE = 3, OP1F_LFO_CLASS_DRUM_FX = 5,
    OP1F_LFO_SCREEN_VALUE = 32, OP1F_LFO_SCREEN_RANDOM = 33, OP1F_LFO_SCREEN_ELEMENT = 34, OP1F_LFO_SCREEN_VELOCITY = 36,
    OP1F_LFO_PLACES = 16, OP1F_LFO_SLOTS = 8
};

static const unsigned OP1F_LFO_KIND_SYNTH = 0x119035a0u;      // + 4 * slot: the slot's LFO kind
static const unsigned OP1F_LFO_KIND_DRUM = 0x119035c0u;
static const unsigned OP1F_LFO_BLOCK_SYNTH = 0x119037e0u;     // + 32 * slot: the slot's eight LFO words
static const unsigned OP1F_LFO_BLOCK_DRUM = 0x11903ae0u;
static const unsigned OP1F_LFO_ENGINE_SYNTH = 0x11904714u;    // + 4 * slot: the synth engine's type
static const unsigned OP1F_LFO_ENGINE_DRUM = 0x11904734u;     // + 4 * slot: the drum engine's type
static const unsigned OP1F_LFO_EFFECT_SYNTH = 0x11904794u;    // + 4 * slot: the effect's type
static const unsigned OP1F_LFO_EFFECT_DRUM = 0x119047b4u;
static const unsigned OP1F_LFO_EIGHT_ENGINE = 0x840ae3e4u;    // + type: not 0 when the engine has eight parameters
static const unsigned OP1F_LFO_EIGHT_EFFECT = 0x840ae3d0u;    // + type: the same for an effect
static const unsigned OP1F_LFO_SCRATCH = 0x11904754u;         // + 4 * lane: the word an apply moves
static const unsigned OP1F_LFO_ROWS = 0x840af940u;            // + 48 * kind + 6 * word: (low, high, speed), 16 bits each
static const unsigned OP1F_LFO_SCREEN = 0x848d2540u;          // the screen the GUI shows
static const unsigned OP1F_LFO_MODE = 0x8400f978u;            // 0 synth, 1 drum
static const unsigned OP1F_LFO_SHOWN_SYNTH = 0x11904704u;     // the slot the GUI shows
static const unsigned OP1F_LFO_SHOWN_DRUM = 0x11904708u;

// The place's host (0 synth, 1 drum) and slot.
static inline unsigned op1f_lfo_host(unsigned place) { return place >= (unsigned)OP1F_LFO_SLOTS ? 1u : 0u; }
static inline unsigned op1f_lfo_slot(unsigned place) { return place & 7u; }

static inline unsigned op1f_lfo_kind(unsigned place) {
    return OP1F_LFO_RD32((op1f_lfo_host(place) ? OP1F_LFO_KIND_DRUM : OP1F_LFO_KIND_SYNTH) + 4u * op1f_lfo_slot(place));
}
static inline const unsigned* op1f_lfo_block(unsigned place) {
    return (const unsigned*)((op1f_lfo_host(place) ? OP1F_LFO_BLOCK_DRUM : OP1F_LFO_BLOCK_SYNTH) + 32u * op1f_lfo_slot(place));
}

// The place of a stock slot's block, or OP1F_LFO_PLACES when `block` is none of them (a pack's own LFO).
static inline unsigned op1f_lfo_place_of_block(const void* block) {
    unsigned b = (unsigned)block;
    if (b >= OP1F_LFO_BLOCK_SYNTH && b < OP1F_LFO_BLOCK_SYNTH + 32u * OP1F_LFO_SLOTS && ((b - OP1F_LFO_BLOCK_SYNTH) & 31u) == 0)
        return (b - OP1F_LFO_BLOCK_SYNTH) >> 5;
    if (b >= OP1F_LFO_BLOCK_DRUM && b < OP1F_LFO_BLOCK_DRUM + 32u * OP1F_LFO_SLOTS && ((b - OP1F_LFO_BLOCK_DRUM) & 31u) == 0)
        return (unsigned)OP1F_LFO_SLOTS + ((b - OP1F_LFO_BLOCK_DRUM) >> 5);
    return (unsigned)OP1F_LFO_PLACES;
}

// The kinds that may carry a choice.
static inline int op1f_lfo_kind_reaches(unsigned kind) {
    return kind == (unsigned)OP1F_LFO_KIND_VALUE || kind == (unsigned)OP1F_LFO_KIND_RANDOM ||
           kind == (unsigned)OP1F_LFO_KIND_ELEMENT || kind == (unsigned)OP1F_LFO_KIND_VELOCITY;
}

// The destination of an LFO of `kind` with words `w`: OP1F_LFO_DEST_ENGINE, OP1F_LFO_DEST_EFFECT or OP1F_LFO_DEST_NONE.
static inline unsigned op1f_lfo_dest(unsigned kind, const unsigned* w) {
    unsigned d = kind == (unsigned)OP1F_LFO_KIND_VALUE ? (w[2] >> 28) : (w[2] >> 27);
    return d == (unsigned)OP1F_LFO_DEST_ENGINE || d == (unsigned)OP1F_LFO_DEST_EFFECT ? d : (unsigned)OP1F_LFO_DEST_NONE;
}

// The part of a destination: OP1F_MORE_ENGINE, OP1F_MORE_EFFECT, or 2 for none.
static inline unsigned op1f_lfo_part(unsigned dest) {
    return dest == (unsigned)OP1F_LFO_DEST_ENGINE ? (unsigned)OP1F_MORE_ENGINE
         : dest == (unsigned)OP1F_LFO_DEST_EFFECT ? (unsigned)OP1F_MORE_EFFECT : 2u;
}

// Whether the place's target of that part has eight parameters (else four).
static inline int op1f_lfo_eight(unsigned place, unsigned which) {
    unsigned host = op1f_lfo_host(place), slot = op1f_lfo_slot(place);
    if (which == (unsigned)OP1F_MORE_ENGINE)
        return OP1F_LFO_RD8(OP1F_LFO_EIGHT_ENGINE + (OP1F_LFO_RD32((host ? OP1F_LFO_ENGINE_DRUM : OP1F_LFO_ENGINE_SYNTH) + 4u * slot) & 15u)) != 0;
    return OP1F_LFO_RD8(OP1F_LFO_EIGHT_EFFECT + (OP1F_LFO_RD32((host ? OP1F_LFO_EFFECT_DRUM : OP1F_LFO_EFFECT_SYNTH) + 4u * slot) & 15u)) != 0;
}

// The last lane: 7 for eight parameters, 3 for four.
static inline unsigned op1f_lfo_last_lane(int eight) { return eight ? 7u : 3u; }

// Whether the stock word of an LFO of `kind` with words `w` sits at the target's last single lane.
static inline int op1f_lfo_at_last(unsigned kind, const unsigned* w, int eight) {
    if (kind == (unsigned)OP1F_LFO_KIND_RANDOM) {
        unsigned n = ((w[7] >> 16) * 10u) >> 15;
        return eight ? n == 7u : (n == 6u || n == 7u);
    }
    return eight ? (w[3] >> 27) == 7u : (w[3] >> 28) == 3u;
}

// Whether `choice` fits an LFO of `kind` with words `w` at `place`: a kind that reaches, the destination the choice's
// part, the stock word at the last lane, and the part riding more than the choice's index more values now. `which`
// and `index` are the choice's when it fits.
static inline int op1f_lfo_fits(unsigned place, unsigned choice, unsigned kind, const unsigned* w, unsigned* which, unsigned* index) {
    if (place >= (unsigned)OP1F_LFO_PLACES || choice == 0 || choice > (unsigned)OP1F_LFO_MORE_LAST || !op1f_lfo_kind_reaches(kind)) return 0;
    unsigned part = choice >= (unsigned)OP1F_LFO_MORE_EFFECT ? (unsigned)OP1F_MORE_EFFECT : (unsigned)OP1F_MORE_ENGINE;
    unsigned i = choice - (part == (unsigned)OP1F_MORE_EFFECT ? (unsigned)OP1F_LFO_MORE_EFFECT : (unsigned)OP1F_LFO_MORE_ENGINE);
    if (op1f_lfo_part(op1f_lfo_dest(kind, w)) != part) return 0;
    if (!op1f_lfo_at_last(kind, w, op1f_lfo_eight(place, part))) return 0;
    if (op1f_more_lfo_count(place, part, 0) <= i) return 0;
    *which = part;
    *index = i;
    return 1;
}

// The place the LFO page shows now, or OP1F_LFO_PLACES when no LFO page of a kind that reaches is shown (key and
// display threads). A pack's page or the base's own top page over it is the caller's to rule out.
static inline unsigned op1f_lfo_page_place() {
    unsigned screen = OP1F_LFO_RD32(OP1F_LFO_SCREEN), mode = OP1F_LFO_RD32(OP1F_LFO_MODE);
    if (screen != (unsigned)OP1F_LFO_SCREEN_VALUE && screen != (unsigned)OP1F_LFO_SCREEN_RANDOM &&
        screen != (unsigned)OP1F_LFO_SCREEN_ELEMENT && screen != (unsigned)OP1F_LFO_SCREEN_VELOCITY) return (unsigned)OP1F_LFO_PLACES;
    if (mode > 1u) return (unsigned)OP1F_LFO_PLACES;
    unsigned slot = OP1F_LFO_RD32(mode ? OP1F_LFO_SHOWN_DRUM : OP1F_LFO_SHOWN_SYNTH);
    if (slot >= (unsigned)OP1F_LFO_SLOTS) return (unsigned)OP1F_LFO_PLACES;
    unsigned place = mode ? (unsigned)OP1F_LFO_SLOTS + slot : slot;
    return op1f_lfo_kind(place) + 31u == screen ? place : (unsigned)OP1F_LFO_PLACES;   // the page of the slot's own kind
}

// The unit's calls (module/build_b65_lfo_walk.cpp), weak as the more unit's: 0 when the unit is not linked.
// Key thread: the red knob's turn on the LFO page; 1 when taken.
extern "C" int op1f_lfo_more_turn(int knob, int turn) OP1F_NAMED("op1f_lfo_more_turn") OP1F_MORE_WEAK;
// Key thread: a key's down (`record` the firmware's, `shifted` as op1f_input_down has it); 1 when taken, and its up
// is then taken by op1f_lfo_more_up.
extern "C" int op1f_lfo_more_down(const unsigned* record, int shifted) OP1F_NAMED("op1f_lfo_more_down") OP1F_MORE_WEAK;
extern "C" int op1f_lfo_more_up(int key) OP1F_NAMED("op1f_lfo_more_up") OP1F_MORE_WEAK;
// Display thread: the name the LFO pages show for (kind, index) of the names function, or 0.
extern "C" const char* op1f_lfo_more_name(unsigned kind, int index) OP1F_NAMED("op1f_lfo_more_name") OP1F_MORE_WEAK;

#endif
