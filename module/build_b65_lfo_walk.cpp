// Base 65: the unit's own LFO reaches more values: the LFO page's side (module/build_r6e_card.h, "Base 65: the unit's
// LFO reaches more values", says the interface; the applies' and the converter's heads and a pack's mark are
// module/build_b65_lfo_more.cpp; the choice itself is kept by the more values unit, module/build_b64_more.cpp).
//
// What the owner does, on the LFO page (T4) of a synth or drum sound whose LFO aims at an engine or an effect with more
// values (a pack's, module/build_r6e_card.h "Base 65: more values"):
//   the red knob (knob 3, unshifted), on the value, element and velocity kinds: turned up while the parameter stands
//       at its end (word 3 at its row's high, the last lane), it walks on into the more values: more 0 at the first
//       turn unit past the end, then one more value every STEP_EIGHT units on a target of eight parameters
//       (STEP_FOUR on four), as far as the last, where it stops (held at the middle of the last one's span, as stock
//       holds the word at its end). Turned down it walks back, and from more 0 back to the last parameter, which never
//       moved: the choice is dropped. Every turn of that knob is taken while a choice is walked; none other is
//   the red tap (key 0x39, unshifted), on the value, element, velocity and random kinds: at the last single lane with
//       more values and no choice, more 0; on a choice that is not the last, the next; on the last, the choice is
//       dropped and the tap goes on to the firmware, which takes its own next step (the first parameter, or "all")
//   the page shows the more value's name where the parameter's name stands (op1f_lfo_more_name, from the knob names'
//       function in module/build_r6d_effects.cpp)
// A choice that no longer fits its LFO (op1f_lfo_fits: another kind, destination or parameter, a load, a pack's swap)
// at two frames in a row is dropped by the frame (op1f_lfo_more_frame, called by the more values unit's frame).
//
// Where it runs. The knob and the tap on the key thread, from module/build_r6d_cards.cpp's op1f_input_turn,
// op1f_input_down and op1f_input_up: after the base's top page and after the packs (none took the event, or none takes
// input), so a pack's page and the base's top page, on screen 77, never reach here; the page's own screen is held here
// too (module/build_b65_lfo_more.h, op1f_lfo_page_place). The name and the frame on the display thread. Nothing here
// says a line but the frame; nothing writes a firmware word: the parameter stays where stock left it. Nothing is divided.
// Compiled for the PC with OP1F_HOST defined, by a harness (tools/tests/host/lfo_walk_test.cpp) that defines the
// stand-ins named below, and the firmware's words (OP1F_LFO_RD32, OP1F_LFO_RD8), before it takes this file in.

#include "build_b65_lfo_more.h"

typedef unsigned int u32;
typedef unsigned char u8;

#ifdef OP1F_HOST
#define SHIFT_HELD() (mock_lfo_shift != 0)
#else
typedef int (*ShiftFn)();                               // 0x8fc24ca4: non-zero while shift is held
#define STOCK_SHIFT ((ShiftFn)0x8fc24ca4u)
#define SHIFT_HELD() (STOCK_SHIFT() != 0)
#endif

enum {
    PLACES = OP1F_LFO_PLACES, WORDS = 8, RED_KNOB = 3, RED_TAP = 0x39, PARAMETER = 3, ROW_BYTES = 48, ROW_WORD_BYTES = 6,
    STEP_EIGHT = 4369, STEP_FOUR = 8738, TURN_MOST = 1 << 24, MISSES = 2
};

static const char LOG_FILE[] = "../src/main/op1f_lfo_walk.cpp";

// The key thread's: what the walk last set or saw at each place, and how far into that choice's span the knob stands
// (0 to the step - 1); whether the red tap's down was taken (its up is then taken too); counts for a reader.
static struct {
    u32 choice[PLACES];
    int into[PLACES];
    u32 tap;
    u32 turns, taps, passed, back;
} walk;

// The display thread's: the frames in a row each place's choice did not fit; drops counted.
static u8 misses[PLACES];
static u32 dropped;

// The place's eight LFO words, read one by one as the firmware's words.
static void words_of(u32 place, u32* w) {
    u32 at = (u32)op1f_lfo_block(place);
    for (u32 k = 0; k < (u32)WORDS; ++k) w[k] = OP1F_LFO_RD32(at + 4u * k);
}

// The high of the parameter's row (word 3) for an LFO of `kind`.
static u32 row_high(u32 kind) {
    u32 at = OP1F_LFO_ROWS + (u32)ROW_BYTES * kind + (u32)ROW_WORD_BYTES * (u32)PARAMETER + 2u;
    return (u32)OP1F_LFO_RD8(at) | ((u32)OP1F_LFO_RD8(at + 1u) << 8);
}

static inline u32 first_of(u32 which) {
    return which == (u32)OP1F_MORE_EFFECT ? (u32)OP1F_LFO_MORE_EFFECT : (u32)OP1F_LFO_MORE_ENGINE;
}

// The LFO page's place now, its kind, its words and the part its destination aims at; 0 when no page of a kind that
// reaches is shown or the destination is no engine or effect.
static int page_of(u32* place, u32* kind, u32* w, u32* part) {
    *place = op1f_lfo_page_place();
    if (*place >= (u32)PLACES) return 0;
    *kind = op1f_lfo_kind(*place);
    if (!op1f_lfo_kind_reaches(*kind)) return 0;
    words_of(*place, w);
    *part = op1f_lfo_part(op1f_lfo_dest(*kind, w));
    return *part == (u32)OP1F_MORE_ENGINE || *part == (u32)OP1F_MORE_EFFECT;
}

// The red knob's turn on the LFO page: 1 when taken.
extern "C" int op1f_lfo_more_turn(int knob, int turn) {
    if (knob != (int)RED_KNOB || SHIFT_HELD()) return 0;
    u32 place = 0, kind = 0, part = 0, w[WORDS];
    if (!page_of(&place, &kind, w, &part) || kind == (u32)OP1F_LFO_KIND_RANDOM) return 0;   // random: the tap alone
    u32 count = op1f_more_lfo_count(place, part, 0);
    int eight = op1f_lfo_eight(place, part);
    int step = eight ? (int)STEP_EIGHT : (int)STEP_FOUR;
    if (turn > (int)TURN_MOST) turn = (int)TURN_MOST;
    if (turn < -(int)TURN_MOST) turn = -(int)TURN_MOST;
    u32 choice = op1f_more_lfo_get(place), which = 0, index = 0;
    int into = 0, walking = choice != 0 && op1f_lfo_fits(place, choice, kind, w, &which, &index);
    if (walking) {
        if (walk.choice[place] != choice) walk.into[place] = step >> 1;          // set by the tap, a load or a pack: from its middle
        into = walk.into[place] + turn;
    } else {
        if (turn <= 0 || count == 0 || (w[PARAMETER] >> 16) != row_high(kind) || !op1f_lfo_at_last(kind, w, eight)) return 0;
        which = part;
        index = 0;
        into = turn - 1;                                                          // the first unit past the end is more 0's
    }
    while (into >= step && index + 1u < count) {
        into -= step;
        ++index;
    }
    if (index + 1u >= count && into > (step >> 1)) into = step >> 1;              // the last: held, as stock holds its end
    while (into < 0) {
        if (index == 0) {                                                         // back past more 0: the last parameter again
            op1f_more_lfo_set(place, 0);
            walk.choice[place] = 0;
            ++walk.back;
            return 1;
        }
        --index;
        into += step;
    }
    u32 next = first_of(which) + index;
    if (next != choice && op1f_more_lfo_set(place, next) != 0) return walking;    // refused: the ride changed under it
    walk.choice[place] = next;
    walk.into[place] = into;
    ++walk.turns;
    return 1;
}

// A key's down: the red tap on the LFO page; 1 when taken.
extern "C" int op1f_lfo_more_down(const unsigned* record, int shifted) {
    if (record == 0 || record[0] != (u32)RED_TAP || shifted || SHIFT_HELD()) return 0;
    u32 place = 0, kind = 0, part = 0, w[WORDS];
    if (!page_of(&place, &kind, w, &part)) return 0;
    u32 count = op1f_more_lfo_count(place, part, 0);
    u32 choice = op1f_more_lfo_get(place), which = 0, index = 0, next = 0;
    if (choice != 0 && op1f_lfo_fits(place, choice, kind, w, &which, &index)) {
        if (index + 1u >= count) {                                                // the last: dropped, and the firmware takes its next step
            op1f_more_lfo_set(place, 0);
            walk.choice[place] = 0;
            ++walk.passed;
            return 0;
        }
        next = choice + 1u;
    } else {
        if (count == 0 || !op1f_lfo_at_last(kind, w, op1f_lfo_eight(place, part))) return 0;
        next = first_of(part);
    }
    if (op1f_more_lfo_set(place, next) != 0) return 0;
    walk.choice[place] = 0;                                                       // a knob's turn then starts from its middle
    walk.tap = 1;
    ++walk.taps;
    return 1;
}

// A key's up: the red tap's, when its down was taken.
extern "C" int op1f_lfo_more_up(int key) {
    if (key != (int)RED_TAP || !walk.tap) return 0;
    walk.tap = 0;
    return 1;
}

// The name the LFO page shows for (kind, index) of the knob names' function: the chosen more value's, for the page's
// place whose choice fits, the kind its part's (0 the engine, 2 the effect), the index the last lane (an effect's
// index may come masked to its four); else 0.
extern "C" const char* op1f_lfo_more_name(unsigned kind, int index) {
    if ((kind != 0u && kind != 2u) || index < 0) return 0;
    u32 place = op1f_lfo_page_place();
    if (place >= (u32)PLACES) return 0;
    u32 w[WORDS], which = 0, i = 0, lfo = op1f_lfo_kind(place), choice = op1f_more_lfo_get(place);
    if (choice == 0) return 0;
    words_of(place, w);
    if (!op1f_lfo_fits(place, choice, lfo, w, &which, &i)) return 0;
    if (which != (kind == 0u ? (u32)OP1F_MORE_ENGINE : (u32)OP1F_MORE_EFFECT)) return 0;
    if (op1f_lfo_eight(place, which) ? (u32)index != 7u : ((u32)index & 3u) != 3u) return 0;
    const Op1fParam* values = 0;
    u32 count = op1f_more_lfo_count(place, which, &values);
    return values != 0 && i < count ? values[i].name : 0;
}

// Whether `choice` fits the place's own LFO now (the slot's kind and words, whatever page is shown): for the pack's set,
// op1f_lfo_more_set (module/build_b64_more.cpp), from a pack's frame or input function on any thread. No line.
extern "C" int op1f_lfo_more_fits_now(unsigned place, unsigned choice) {
    if (place >= (u32)PLACES || choice == 0) return 0;
    u32 w[WORDS], which = 0, index = 0;
    words_of(place, w);
    return op1f_lfo_fits(place, choice, op1f_lfo_kind(place), w, &which, &index);
}

// Once a frame (the display thread, from the more values unit's frame): each place's choice held to its LFO's words;
// one that does not fit at two frames in a row is dropped, with a line. The drop compares and clears (op1f_more_lfo_drop):
// a choice the key thread set since the read is kept.
extern "C" void op1f_lfo_more_frame() {
    for (u32 place = 0; place < (u32)PLACES; ++place) {
        u32 choice = op1f_more_lfo_get(place), w[WORDS], which = 0, index = 0;
        if (choice == 0) {
            misses[place] = 0;
            continue;
        }
        words_of(place, w);
        if (op1f_lfo_fits(place, choice, op1f_lfo_kind(place), w, &which, &index)) {
            misses[place] = 0;
            continue;
        }
        if (++misses[place] < (u8)MISSES) continue;
        misses[place] = 0;
        if (!op1f_more_lfo_drop(place, choice)) continue;                        // a newer choice set since the read: kept
        ++dropped;
        op1f_log(3, LOG_FILE, 1, "lfo: place %u's LFO no longer reaches its more value (choice %u): the choice is dropped", place, choice);
    }
}
