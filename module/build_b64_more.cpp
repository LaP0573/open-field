// Base 65: more values (the unit came with base 65; its files keep the name build_b64_more). An engine (level 9), an
// effect (level 8) or a drum engine that sounds (base 63) may declare up to OP1F_MORE_MOST values beside its knob values
// (module/build_r6e_card.h, "Base 65: more values", says the interface and its rules). This unit keeps them for every
// place, as the base keeps the knob values, and offers the pack's helpers. It also keeps which more value the place's
// own LFO moves ("Base 65: the unit's LFO reaches more values"; the LFO page's side is module/build_b65_lfo_more.cpp).
// The other units call it (module/build_b64_more.h names the calls, the threads and the ticks):
//   a ride (the display thread, op1f_more_ride): what a place rides now, picked (the starts, the member part replaced,
//       the member text handed to the values unit) or loaded (the kept part of that name, held to its ranges, or the
//       starts). A table's tail is held to its rules at its first sight, once (a byte for each ask of each card): a
//       tail that breaks one is used without its more values, with one line; a table of its level alone, a count of 0,
//       a drum engine of a page alone and an effect layer have none, with no line
//   a hand (the audio thread, op1f_more_hand, at an engine's render and an effect's process): the values as set with
//       the move kept for this tick, held to range, kept as heard between two steps of a sequence word
//   a wave (the audio thread, op1f_more_wave_in and op1f_more_wave_out, around an LFO layer's wave): the values handed
//       and what the wave changed kept as a move for one block, keyed as the engines unit keys its moves
//   the member (the display thread): its text for the values unit (op1f_more_member_text), a loaded one taken
//       (op1f_more_member_taken), a part of a pack that is away kept and written back as it was loaded. A part taken
//       writes the kept part, never the ride before the load, until its unit tells the ride again (`taken`); a ride
//       told again with no member taken since keeps the values set (the effects unit reads a member twice at the start)
//   the helpers (op1f_more_get, op1f_more_heard from the pack's frame or input function, op1f_more_set from its frame
//       function), the card and the thread held as level 8's helpers hold them (module/build_r6d_effects.cpp)
//   a frame (the display thread, op1f_more_frame, at the end of the values unit's frame): the LFO page's frame first
//       (op1f_lfo_more_frame, weak); a value as heard too old marked so; the member of each place whose values or LFO
//       choice were set since (once, however many) or that the values unit answered OP1F_NOT_NOW to handed it; a member
//       taken since drops that write
//   the LFO choice (op1f_more_lfo_get, op1f_more_lfo_set from the key or display thread, op1f_lfo_more_get and
//       op1f_lfo_more_set from a pack's frame or input function, the latter held to the place's LFO now by the LFO
//       page's op1f_lfo_more_fits_now, weak): one word a place, written into the member as the part's "lfo"; dropped
//       when its part's ride changes, taken from a loaded part with its values. A drop of a choice read before is a
//       compare and clear under the mask (lfo_swap, op1f_more_lfo_drop): a choice the key thread set since is kept
//   an LFO's move (the audio thread, op1f_more_lfo_move, from the apply of the place's LFO): kept for the part, up to
//       four sources, and added by the part's next hand, which clears them
//
// The threads. The display thread writes a place's ride and its set values; the audio thread reads them, and writes
// the heard values and the moves. A ride's table is written last and cleared first when it changes, so that a hand
// that finds the table it rides finds that table's count and values. A set value is one store. An input function may
// run on the key thread or the audio thread: the helpers it may call read and write nothing but single words (the owed
// word under the mask: the key thread sets LFO choices too), and say no line. Nothing here says a line but from the display thread; nothing waits; nothing is divided by a number that is
// not a power of two. Compiled for the PC with OP1F_HOST defined, by a harness (tools/tests/host/more_test.cpp) that
// defines the stand-ins named below before it takes this file in.

#include "build_r6e_card.h"
#include "build_r5_base.h"                              // and through it build_r3_base.h: op1f_cards_2, op1f_cards_lists, op1f_cards_verdict, op1f_cards_inside
#include "build_b64_more.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

#ifdef OP1F_HOST
// The harness's stand-ins: the masks, the clock, the values unit's call and the LFO page's frame and fit (pointers: 0
// when away).
#define MASK_OFF(mask) ((mask) = mock_mask_off())
#define MASK_ON(mask) mock_mask_on(mask)
#define BARRIER()
static inline u32 cycles_now() { return mock_cycles(); }
#define KEEPS_HERE (mock_keeps_more_set != 0)
#define KEEPS_SET (*mock_keeps_more_set)
#define LFO_FRAME_HERE (mock_lfo_more_frame != 0)
#define LFO_FRAME (*mock_lfo_more_frame)
#define LFO_FITS_HERE (mock_lfo_more_fits_now != 0)
#define LFO_FITS (*mock_lfo_more_fits_now)
#else
#define MASK_OFF(mask) asm volatile("cli %0;" : "=d"(mask) : : "memory")
#define MASK_ON(mask) asm volatile("sti %0;" : : "d"(mask) : "memory")
#define BARRIER() asm volatile("" : : : "memory")
static inline u32 cycles_now() {
    u32 c;
    asm volatile("%0 = CYCLES;" : "=d"(c) : : "memory");
    return c;
}
#define KEEPS_HERE (&op1f_keeps_more_set != 0)
#define KEEPS_SET op1f_keeps_more_set
#define LFO_FRAME_HERE (&op1f_lfo_more_frame != 0)
#define LFO_FRAME op1f_lfo_more_frame
#define LFO_FITS_HERE (&op1f_lfo_more_fits_now != 0)
#define LFO_FITS op1f_lfo_more_fits_now
#endif

// The cards unit's: the card's slot + 1 while the base calls that card's frame function, else 0.
extern "C" u32 op1f_cards_calling() OP1F_NAMED("op1f_cards_calling");

// The mark of a base that keeps and hands more values (a constant 1).
const unsigned op1f_more_1 = 1;

enum {
    PLACES = OP1F_MORE_PLACES, MASTER = OP1F_PLACE_MASTER, DRUM = OP1F_PLACE_DRUM, MOST = OP1F_MORE_MOST,
    PARTS = 2 * MASTER + 1, WAVE_PARTS = 2 * MASTER, CARDS = OP1F_SLOTS_MOST, ASKS = OP1F_ASKS_MOST,
    CARD_4_BYTES = OP1F_CARD_LEVEL_4_BYTES, HEAD_BYTES = 28, PARAM_BYTES = 28, SPAN_MOST = 65535,
    TEXT_ROOM = 2048, HEARD_TRIES = 4
};
static_assert(PLACES == MASTER + 1 && MOST <= 64 && sizeof(Op1fParam) == PARAM_BYTES && sizeof(Op1fKindHead) == HEAD_BYTES,
              "places 0 to 16, two words of bits a part");
static const u32 HEARD_CYCLES = 4643991u;              // eight blocks of 128 frames at 88,200 a second, as the effects unit's

// The three kinds of table with more values, as module/build_r6e_card.h lays them: where the tail is, the size.
enum { KIND_ENGINE = 0, KIND_DRUM = 1, KIND_EFFECT = 2, KINDS = 3 };
static const u32 TAIL_AT[KINDS] = {OP1F_PLACE_IN(Op1fEngineMore, more), OP1F_PLACE_IN(Op1fDrumVoicesMore, more),
                                   OP1F_PLACE_IN(Op1fEffectMore, more)};
static const u32 MORE_BYTES[KINDS] = {OP1F_ENGINE_MORE_BYTES, OP1F_DRUM_VOICES_MORE_BYTES, OP1F_EFFECT_MORE_BYTES};

static const char LOG_FILE[] = "../src/main/op1f_more.cpp";

// ---------------------------------------------------------------- the state

// A part: a place's engine (place * 2) or effect (place * 2 + 1), the master's effect last (32).
// The ride: the display thread writes it, the audio thread reads it. `table` 0 while the part rides no table with
// more values; `set` the values as set, each less its value's low (the span is at most 65535).
struct Part {
    const void* volatile table;
    const Op1fParam* volatile params;
    volatile u32 count;
    volatile u16 set[MOST];
};
static Part parts[PARTS];

// The part as a loaded member had it (the display thread's, but `has_lfo`): its name, its list (whole numbers,
// saturated to 32 bits; a bit of `not_whole` for a member that was not one), its "lfo" (`lfo`, a whole number, while
// `has_lfo`; cleared by a choice set on the place from any thread, one word). Dropped at a pick of that part.
struct Kept {
    char name[16];
    u32 present, count;
    u32 not_whole[2];
    int values[MOST];
    volatile u32 has_lfo;
    int lfo;
};
static Kept kept[PARTS];

// Base 65: the choice of each place's own LFO (places 0 to 15): 0, OP1F_LFO_MORE_ENGINE + index or OP1F_LFO_MORE_EFFECT
// + index. One word: any thread reads it; the key and display threads write it.
static volatile u32 lfo_choice[MASTER];

// Base 65: the LFO moves of a part (the audio thread's alone; places 0 to 15): `count` sources, in the order of their
// last move (the oldest first), each with the ride it was made on, the value's number and the apply's output.
enum { LFO_SOURCES = 4 };
struct LfoMove {
    const void* source;
    const void* table;
    u32 index;
    int move16;
};
struct LfoMoves {
    u32 count;
    LfoMove at[LFO_SOURCES];
};
static LfoMoves lfo_moves[WAVE_PARTS];

// The values as last handed, the move applied, each less its value's low (the audio thread writes them between two
// steps of `seq`, odd while it writes; op1f_more_heard reads them between two reads of it). `table` the ride they are
// of, `stamp` the cycle counter at the hand; `live` set by each hand and cleared by the frame once the stamp is older
// than HEARD_CYCLES (a count of cycles comes round every ten seconds).
struct Heard {
    volatile u32 seq;
    const void* volatile table;
    volatile u32 stamp, live;
    volatile u16 values[MOST];
};
static Heard heard[PARTS];

// A wave's move (the audio thread's alone; places 0 to 15). `hand_tick` the last hand's tick + 1 (0: none yet, an
// engine's part only); `handed_*` what op1f_more_wave_in handed; `move_table` the ride the move is of (0: none),
// `move_tick` the tick of the hands it plays at; `offset` each value's move as a distance, a bit of `down` set when it
// takes away.
struct Move {
    u32 hand_tick;
    const void* handed_table;
    u32 handed_count, handed_tick;
    const void* move_table;
    u32 move_tick;
    u32 down[2];
    u16 offset[MOST];
};
static Move moves[WAVE_PARTS];

// A table's verdict, a byte for each ask of each card: 0 not seen yet, else its count of more values + 1 (1: none, or
// a tail that breaks a rule). The display thread writes it once, at the table's first sight, with the line.
static volatile u8 seen[CARDS * ASKS];

// A part a loaded member was taken for (op1f_more_member_taken) whose unit has not told its ride since (the display
// thread's): its member text is the kept part's, never the ride before the load's, until that unit's next ride.
static u8 taken[PARTS];

static volatile u32 owed;                              // a bit a place: its member text to hand to the values unit at the frame
static u32 refused_said;                               // a bit a place: a refusal of the values unit said
static char text_room[TEXT_ROOM];                      // the member text handed (the display thread's)

// A place's bit of `owed` set or cleared under the mask: the key thread sets LFO choices (op1f_more_lfo_set).
static void owe(u32 bit, u32 on) {
    u32 mask;
    MASK_OFF(mask);
    if (on) owed |= bit;
    else owed &= ~bit;
    MASK_ON(mask);
}

// Base 65: a place's LFO choice swapped from `was` (as the caller read it) to `now` under the mask, only while the word
// still holds `was`: a choice the key thread set since is kept. `owe_it`: the member owed too. Answers 1 when swapped.
static u32 lfo_swap(u32 place, u32 was, u32 now, u32 owe_it) {
    u32 mask, done = 0;
    MASK_OFF(mask);
    if (lfo_choice[place] == was) {
        lfo_choice[place] = now;
        if (owe_it) owed |= 1u << place;
        done = 1;
    }
    MASK_ON(mask);
    return done;
}

// ---------------------------------------------------------------- small things

static int held(int v, int low, int high) {
    return v < low ? low : v > high ? high : v;
}

static int valid(u32 place, u32 which) {
    return (place < (u32)MASTER && which <= 1u) || (place == (u32)MASTER && which == 1u);
}

static u32 part_of(u32 place, u32 which) {
    return place < (u32)MASTER ? 2u * place + which : 2u * (u32)MASTER;
}

static u32 kind_of(u32 place, u32 which) {
    return which ? (u32)KIND_EFFECT : place < (u32)DRUM ? (u32)KIND_ENGINE : (u32)KIND_DRUM;
}

// An LFO choice's part (0 the engine, 1 the effect) and its value's number; the choice of a part's value.
static u32 lfo_which(u32 choice) {
    return choice >= (u32)OP1F_LFO_MORE_EFFECT ? 1u : 0u;
}

static u32 lfo_index(u32 choice) {
    return choice - (choice >= (u32)OP1F_LFO_MORE_EFFECT ? (u32)OP1F_LFO_MORE_EFFECT : (u32)OP1F_LFO_MORE_ENGINE);
}

static u32 lfo_choice_of(u32 which, u32 index) {
    return (which ? (u32)OP1F_LFO_MORE_EFFECT : (u32)OP1F_LFO_MORE_ENGINE) + index;
}

static int value_at(const Part* p, u32 k) {
    return (int)((u32)p->params[k].low + (u32)p->set[k]);
}

static int inside(u32 at, const Op1fCardSlot* slot, u32 bytes) {
    return at >= slot->first && at < slot->end && slot->end - at >= bytes;
}

static int name_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_';
}

// A name of 1 to 15 characters of the rule, zero padded to 16.
static int name_ok(const char* n) {
    if (n[0] == 0 || n[15] != 0) return 0;
    u32 c = 0;
    while (c < 15u && n[c] != 0) {
        if (!name_char(n[c])) return 0;
        ++c;
    }
    for (; c < 16u; ++c)
        if (n[c] != 0) return 0;
    return 1;
}

static int same_name(const char* a, const char* b) {
    for (u32 c = 0; c < 16u; ++c) {
        if (a[c] != b[c]) return 0;
        if (a[c] == 0) return 1;
    }
    return 1;
}

// A name of 16 bytes (zero ended or not) into `out` (17 bytes), for a line.
static void name_copy(char* out, const char* in) {
    u32 c = 0;
    for (; c < 16u && in[c] != 0; ++c) out[c] = in[c];
    out[c] = 0;
}

// Text into a room that keeps a byte for the zero; `full` once something did not fit.
struct Out { char* at; u32 used, room, full; };

static void out_char(Out* o, char c) {
    if (o->used + 1u < o->room) o->at[o->used] = c;
    else o->full = 1;
    ++o->used;
}

static void out_text(Out* o, const char* t) {
    while (*t) out_char(o, *t++);
}

static const u32 TENS[10] = {1000000000u, 100000000u, 10000000u, 1000000u, 100000u, 10000u, 1000u, 100u, 10u, 1u};

// A whole number in decimal, with no division.
static void out_int(Out* o, int v) {
    u32 m = v < 0 ? 0u - (u32)v : (u32)v;
    if (v < 0) out_char(o, '-');
    u32 begun = 0;
    for (u32 k = 0; k < 10u; ++k) {
        u32 d = 0;
        while (m >= TENS[k]) {
            m -= TENS[k];
            ++d;
        }
        if (d != 0 || begun || k == 9u) {
            out_char(o, (char)('0' + d));
            begun = 1;
        }
    }
}

// ---------------------------------------------------------------- the tail's check

enum { WHY_NONE = 0, WHY_WHERE = 1, WHY_COUNT = 2, WHY_NAME = 3, WHY_TAKEN = 4, WHY_RANGE = 5, WHY_START = 6 };

// The count of more values of a table of kind `kind` in the pack `in`, 0 for none. `*why` WHY_NONE when the table has
// none or a tail in order, else what is wrong (`*at` the value, or the count).
static u32 tail_check(const void* table, u32 kind, const Op1fCardSlot* in, u32* why, u32* at) {
    *why = WHY_NONE;
    *at = 0;
    u32 t = (u32)table;
    if (t == 0 || (t & 3u) != 0 || !inside(t, in, (u32)HEAD_BYTES)) {
        *why = WHY_WHERE;
        return 0;
    }
    const Op1fKindHead* head = (const Op1fKindHead*)table;
    if (kind == (u32)KIND_DRUM && (head->flags & (u32)OP1F_DRUM_ENGINE_VOICES) == 0) return 0;     // a page alone
    if (kind == (u32)KIND_EFFECT && (head->flags & (u32)OP1F_EFFECT_LAYER) != 0) return 0;         // a layer: no values
    if (head->bytes < MORE_BYTES[kind]) return 0;                                                  // the table of its level
    if (!inside(t, in, MORE_BYTES[kind])) {
        *why = WHY_WHERE;
        return 0;
    }
    const Op1fMoreTable* tail = (const Op1fMoreTable*)(t + TAIL_AT[kind]);
    u32 n = tail->count;
    if (n == 0) return 0;
    if (n > (u32)MOST) {
        *why = WHY_COUNT;
        *at = n;
        return 0;
    }
    u32 v = (u32)tail->values;
    if (v == 0 || (v & 3u) != 0 || !inside(v, in, n * (u32)PARAM_BYTES)) {
        *why = WHY_WHERE;
        return 0;
    }
    const Op1fParam* knobs = 0;
    u32 knob_count = 0;
    if (kind == (u32)KIND_ENGINE) {
        const Op1fEngine* e = (const Op1fEngine*)table;
        knobs = e->params;
        knob_count = e->count > (u32)OP1F_ENGINE_VALUES_MOST ? (u32)OP1F_ENGINE_VALUES_MOST : e->count;
    } else if (kind == (u32)KIND_EFFECT) {
        const Op1fEffect* f = (const Op1fEffect*)table;
        knobs = f->params;
        knob_count = f->count > (u32)OP1F_EFFECT_VALUES_MOST ? (u32)OP1F_EFFECT_VALUES_MOST : f->count;
    }
    const Op1fParam* p = tail->values;
    for (u32 i = 0; i < n; ++i) {
        *at = i;
        if (!name_ok(p[i].name)) {
            *why = WHY_NAME;
            return 0;
        }
        for (u32 k = 0; k < knob_count; ++k)
            if (same_name(p[i].name, knobs[k].name)) {
                *why = WHY_TAKEN;
                return 0;
            }
        for (u32 k = 0; k < i; ++k)
            if (same_name(p[i].name, p[k].name)) {
                *why = WHY_TAKEN;
                return 0;
            }
        if (p[i].low >= p[i].high || (u32)p[i].high - (u32)p[i].low > (u32)SPAN_MOST) {
            *why = WHY_RANGE;
            return 0;
        }
        if (p[i].start < p[i].low || p[i].start > p[i].high) {
            *why = WHY_START;
            return 0;
        }
    }
    return n;
}

// The kind of an ask that may have more values, or KINDS.
static u32 kind_of_ask(u32 ask_kind) {
    return ask_kind == (u32)OP1F_ASK_ENGINE ? (u32)KIND_ENGINE : ask_kind == (u32)OP1F_ASK_DRUM_ENGINE ? (u32)KIND_DRUM
         : ask_kind == (u32)OP1F_ASK_EFFECT ? (u32)KIND_EFFECT : (u32)KINDS;
}

// The verdict of the ask `ask` of the card at `slot` (in use), its table of kind `kind`: its count of more values, 0
// for none. `display` 1 on the display thread: the first sight is kept, with its line; 0 (an input function's
// thread) reads it, or checks it again with no line and keeps nothing.
static u32 verdict(u32 slot, u32 ask, u32 kind, u32 display) {
    u32 b = seen[slot * (u32)ASKS + ask];
    if (b != 0) return b - 1u;
    const Op1fCardSlot* in = &op1f_cards_2.slots[slot];
    const void* table = in->card->asks[ask].what;
    u32 why = 0, at = 0;
    u32 n = tail_check(table, kind, in, &why, &at);
    if (!display) return n;
    if (why != (u32)WHY_NONE) {
        char tname[17], pname[17], said[64];
        u32 t = (u32)table;
        if (t != 0 && (t & 3u) == 0 && inside(t, in, (u32)HEAD_BYTES)) name_copy(tname, ((const Op1fKindHead*)table)->name);
        else tname[0] = 0;
        name_copy(pname, in->card->name);
        Out o = {said, 0, sizeof said, 0};
        if (why == (u32)WHY_WHERE) out_text(&o, "its tail or its values are not inside its pack");
        else if (why == (u32)WHY_COUNT) {
            out_text(&o, "it declares ");
            out_int(&o, (int)at);
            out_text(&o, ", at most 64");
        } else {
            out_text(&o, "value ");
            out_int(&o, (int)at);
            out_text(&o, why == (u32)WHY_NAME ? "'s name breaks the rule" : why == (u32)WHY_TAKEN ? "'s name is taken"
                       : why == (u32)WHY_RANGE ? "'s range is not in order" : "'s start is outside its range");
        }
        said[o.used < sizeof said ? o.used : sizeof said - 1u] = 0;
        op1f_log(1, LOG_FILE, 1, "more values: '%s' of '%s' is used without its more values: %s", tname, pname, said);
    }
    seen[slot * (u32)ASKS + ask] = (u8)(n + 1u);
    return n;
}

// The card's slot of `table` of kind `kind` (an ask of that kind pointing at it), and its ask: 1, or 0 when no card in
// use has it. The display thread, at a ride.
static int find_ask(const void* table, u32 kind, u32* slot, u32* ask) {
    op1f_cards_lists();
    u32 count = op1f_cards_2.count > (u32)CARDS ? (u32)CARDS : op1f_cards_2.count;
    for (u32 s = 0; s < count; ++s) {
        const Op1fCard* card = op1f_cards_2.slots[s].card;
        if (card == 0 || op1f_cards_verdict(s) != 0) continue;
        if (card->bytes < (u32)CARD_4_BYTES || card->asks == 0) continue;
        u32 n = card->ask_count > (u32)ASKS ? (u32)ASKS : card->ask_count;
        for (u32 a = 0; a < n; ++a)
            if (card->asks[a].what == table && kind_of_ask(card->asks[a].kind) == kind) {
                *slot = s;
                *ask = a;
                return 1;
            }
    }
    return 0;
}

// ---------------------------------------------------------------- the member's text

// A part's text: "engine" or "effect", then its name and values: the ride's, or the kept part's where the part rides
// none or a loaded member was taken and its unit has not told the ride since; then "lfo": the place's LFO choice when
// it is the ride's part's, or the kept part's as it was loaded. 0 when the part has none.
static u32 part_text(Out* o, u32 place, u32 which, u32 first) {
    u32 i = part_of(place, which);
    const Part* p = &parts[i];
    const Kept* k = &kept[i];
    const void* table = taken[i] ? (const void*)0 : (const void*)p->table;
    const char* name;
    u32 n, lfo_there = 0;
    int lfo = 0;
    if (table != 0 && p->count != 0) {
        name = ((const Op1fKindHead*)table)->name;
        n = p->count;
        u32 c = place < (u32)MASTER ? lfo_choice[place] : 0u;
        if (c != 0 && lfo_which(c) == which && lfo_index(c) < n) {
            lfo_there = 1;
            lfo = (int)lfo_index(c);
        }
    } else if (k->present) {
        name = k->name;
        n = k->count;
        lfo = k->lfo;
        lfo_there = k->has_lfo;
    } else {
        return 0;
    }
    if (!first) out_text(o, ", ");
    out_text(o, which ? "\"effect\": {\"name\": \"" : "\"engine\": {\"name\": \"");
    for (u32 c = 0; c < 15u && name[c] != 0; ++c) out_char(o, name_char(name[c]) ? name[c] : '_');
    out_text(o, "\", \"values\": [");
    for (u32 v = 0; v < n; ++v) {
        if (v) out_text(o, ", ");
        if (table != 0 && p->count != 0) out_int(o, value_at(p, v));
        else if (k->not_whole[v >> 5] & (1u << (v & 31u))) out_text(o, "null");
        else out_int(o, k->values[v]);
    }
    out_text(o, "]");
    if (lfo_there) {
        out_text(o, ", \"lfo\": ");
        out_int(o, lfo);
    }
    out_text(o, "}");
    return 1;
}

extern "C" int op1f_more_member_text(unsigned place, char* out, unsigned room) {
    if (place >= (u32)PLACES || out == 0) return 0;
    Out o = {out, 0, room, 0};
    out_char(&o, '{');
    u32 any = 0;
    for (u32 which = 0; which < 2u; ++which)
        if (valid(place, which)) any |= part_text(&o, place, which, any == 0);
    if (!any) {
        if (room) out[0] = 0;
        return 0;
    }
    out_char(&o, '}');
    if (o.full) {
        if (room) out[0] = 0;
        return OP1F_TOO_LARGE;
    }
    out[o.used] = 0;
    return (int)o.used;
}

// The place's member handed to the values unit (at a pick, and from the frame for a place owed); kept owed when it
// answers OP1F_NOT_NOW.
static void tell_keeps(u32 place) {
    u32 bit = 1u << place;
    owe(bit, 0u);
    if (!KEEPS_HERE) return;
    int n = op1f_more_member_text(place, text_room, (u32)TEXT_ROOM);
    if (n < 0) return;                                                              // never: the room holds two whole parts
    int answer = KEEPS_SET(place, n > 0 ? text_room : (const char*)0);
    if (answer == (int)OP1F_NOT_NOW) {
        owe(bit, 1u);
        return;
    }
    if (answer < 0 && (refused_said & bit) == 0) {
        refused_said |= bit;
        op1f_log(1, LOG_FILE, 2, "more values: the values unit refused place %u's member (%d): it is not kept", place, answer);
    }
}

// ---------------------------------------------------------------- the ride

// Base 65: part i's ride just written (the display thread). The kept part's "lfo" (`from`: the ride took the kept
// part) becomes the place's choice when it is below the ride's count `n` and the place has no choice of its other part
// (the other part's kept "lfo" then dropped: one part a place); else the place's choice is dropped when it is this
// part's. Each a swap from the choice read (lfo_swap): one the key thread set in between is kept. Neither owes the
// member: a pick hands it at once, a load keeps it as loaded.
static void lfo_ridden(u32 i, u32 from, u32 n) {
    if (i >= (u32)WAVE_PARTS) return;
    u32 place = i >> 1, which = i & 1u;
    const Kept* k = &kept[i];
    u32 c = lfo_choice[place];
    u32 mine = c != 0 && lfo_which(c) == which;
    if (from && k->has_lfo && k->lfo >= 0 && (u32)k->lfo < n && (c == 0 || mine)) {
        if (lfo_swap(place, c, lfo_choice_of(which, (u32)k->lfo), 0u)) kept[i ^ 1u].has_lfo = 0;
    } else if (mine) {
        lfo_swap(place, c, 0u, 0u);
    }
}

// The part's ride written: `table` with `n` values (`params`), each at its start or as the kept part of its name has
// it (`take`). The table cleared first when it changes, written last. Then the place's LFO choice (lfo_ridden).
static void publish(u32 i, const void* table, const Op1fParam* params, u32 n, u32 take) {
    Part* p = &parts[i];
    const Kept* k = &kept[i];
    if (table == 0 || n == 0) {
        p->table = 0;
        BARRIER();
        p->count = 0;
        p->params = 0;
        lfo_ridden(i, 0u, 0u);
        return;
    }
    if (p->table != table || p->count != n || p->params != params) {
        p->table = 0;
        BARRIER();
        p->params = params;
        p->count = n;
    }
    u32 from = take && k->present && same_name(k->name, ((const Op1fKindHead*)table)->name);
    for (u32 v = 0; v < n; ++v) {
        int low = params[v].low, high = params[v].high, x = params[v].start;
        if (from && v < k->count && (k->not_whole[v >> 5] & (1u << (v & 31u))) == 0) x = held(k->values[v], low, high);
        p->set[v] = (u16)((u32)x - (u32)low);
    }
    BARRIER();
    p->table = table;
    lfo_ridden(i, from, n);
}

extern "C" void op1f_more_ride(unsigned place, unsigned which, const void* table, unsigned how) {
    if (!valid(place, which) || (how != (u32)OP1F_MORE_PICKED && how != (u32)OP1F_MORE_LOADED)) return;
    u32 i = part_of(place, which), kind = kind_of(place, which), n = 0, slot = 0, ask = 0;
    const Op1fParam* params = 0;
    if (table != 0 && find_ask(table, kind, &slot, &ask)) {
        n = verdict(slot, ask, kind, 1u);
        if (n != 0) params = ((const Op1fMoreTable*)((u32)table + TAIL_AT[kind]))->values;
    }
    u32 fresh = taken[i];                                                           // a member taken since the part's last ride
    taken[i] = 0;
    if (how == (u32)OP1F_MORE_PICKED) {
        kept[i].present = 0;
        publish(i, n ? table : 0, params, n, 0u);
        tell_keeps(place);
    } else if (fresh || n == 0 || parts[i].table != table) {
        publish(i, n ? table : 0, params, n, 1u);
    }                                                                               // the same ride told again: its values stay
}

// ---------------------------------------------------------------- a loaded member

// A small reader of JSON text, for the member alone.
struct Scan { const char* at; u32 bad; };

static void blank(Scan* s) {
    while (*s->at == ' ' || *s->at == '\t' || *s->at == '\n' || *s->at == '\r') ++s->at;
}

static int eat(Scan* s, char c) {
    blank(s);
    if (*s->at != c) return 0;
    ++s->at;
    return 1;
}

static int hex_char(char x) {
    return (x >= '0' && x <= '9') || (x >= 'a' && x <= 'f') || (x >= 'A' && x <= 'F');
}

// A string: its plain characters into `out` (up to room - 1, zero ended on every way out, a string not in order too);
// answers 1 when it held no escape and fit, 0 otherwise (and `bad` set when it is not in order: the text ends in it, a
// control character, an escape JSON does not have).
static int string_in(Scan* s, char* out, u32 room) {
    u32 plain = 1, n = 0, whole = 0;
    if (eat(s, '"'))
        for (;;) {
            char c = *s->at;
            if (c == 0 || (u8)c < 0x20u) break;
            ++s->at;
            if (c == '"') {
                whole = 1;
                break;
            }
            if (c == '\\') {
                plain = 0;
                char e = *s->at;
                if (e != '"' && e != '\\' && e != '/' && e != 'b' && e != 'f' && e != 'n' && e != 'r' && e != 't' && e != 'u') break;
                ++s->at;
                if (e == 'u') {
                    u32 h = 0;
                    while (h < 4u && hex_char(*s->at)) {
                        ++s->at;
                        ++h;
                    }
                    if (h < 4u) break;
                }
                continue;
            }
            if (n + 1u < room) out[n] = c;
            else plain = 0;
            ++n;
        }
    if (room) out[n + 1u < room ? n : room - 1u] = 0;
    if (!whole) {
        s->bad = 1;
        return 0;
    }
    return (int)plain;
}

// A number: a whole number (digits, a minus) into `*out`, saturated to 32 bits, and 1; a number with a fraction or an
// exponent read through and 0.
static int number_in(Scan* s, int* out) {
    blank(s);
    u32 minus = 0, mag = 0, digits = 0, whole = 1;
    if (*s->at == '-') {
        minus = 1;
        ++s->at;
    }
    while (*s->at >= '0' && *s->at <= '9') {
        u32 d = (u32)(*s->at - '0');
        mag = mag >= 214748365u ? 0x80000000u : mag * 10u + d;
        if (mag > 0x80000000u) mag = 0x80000000u;
        ++digits;
        ++s->at;
    }
    if (digits == 0) {
        s->bad = 1;
        return 0;
    }
    if (*s->at == '.') {
        whole = 0;
        ++s->at;
        if (!(*s->at >= '0' && *s->at <= '9')) s->bad = 1;
        while (*s->at >= '0' && *s->at <= '9') ++s->at;
    }
    if (*s->at == 'e' || *s->at == 'E') {
        whole = 0;
        ++s->at;
        if (*s->at == '+' || *s->at == '-') ++s->at;
        if (!(*s->at >= '0' && *s->at <= '9')) s->bad = 1;
        while (*s->at >= '0' && *s->at <= '9') ++s->at;
    }
    *out = minus ? (int)(0u - mag) : mag > 0x7fffffffu ? 0x7fffffff : (int)mag;
    return (int)whole;
}

static int word_in(Scan* s, const char* w) {
    const char* a = s->at;
    while (*w) {
        if (*a != *w) return 0;
        ++a;
        ++w;
    }
    s->at = a;
    return 1;
}

// Any value read through, nested at most `depth` deep.
static void skip_value(Scan* s, u32 depth) {
    blank(s);
    char c = *s->at;
    if (depth == 0) {
        s->bad = 1;
        return;
    }
    if (c == '"') {
        char none[1];
        string_in(s, none, 1u);
    } else if (c == '-' || (c >= '0' && c <= '9')) {
        int v = 0;
        number_in(s, &v);
    } else if (c == '{' || c == '[') {
        char close = c == '{' ? '}' : ']';
        ++s->at;
        if (eat(s, close)) return;
        while (!s->bad) {
            if (c == '{') {
                char none[1];
                string_in(s, none, 1u);
                if (!eat(s, ':')) s->bad = 1;
            }
            skip_value(s, depth - 1u);
            if (eat(s, ',')) continue;
            if (!eat(s, close)) s->bad = 1;
            break;
        }
    } else if (!word_in(s, "true") && !word_in(s, "false") && !word_in(s, "null")) {
        s->bad = 1;
    }
}

// A part {"name": "...", "values": [...], "lfo": n} into `k`; present when its name is one of the rule. "lfo" kept
// when it is a whole number (saturated to 32 bits), else none.
static void part_in(Scan* s, Kept* k) {
    u32 named = 0;
    k->present = 0;
    k->count = 0;
    k->not_whole[0] = k->not_whole[1] = 0;
    k->name[0] = 0;
    k->has_lfo = 0;
    k->lfo = 0;
    if (!eat(s, '{')) {
        s->bad = 1;
        return;
    }
    if (eat(s, '}')) return;
    while (!s->bad) {
        char key[16];
        int plain = string_in(s, key, sizeof key);
        if (!eat(s, ':')) s->bad = 1;
        if (s->bad) return;
        if (plain && key[0] == 'n' && same_name(key, "name")) {
            char name[17];
            blank(s);
            if (*s->at != '"') {
                skip_value(s, 8u);
                named = 0;
            } else {
                int ok = string_in(s, name, sizeof name);                           // zero ended, whatever it answers
                u32 c = 0;
                while (c < 16u && name[c] != 0) ++c;
                named = 0;
                if (ok && c >= 1u && c <= 15u) {
                    for (u32 z = 0; z < 16u; ++z) k->name[z] = z < c ? name[z] : 0;
                    named = name_ok(k->name);
                }
            }
        } else if (plain && same_name(key, "values")) {
            k->count = 0;
            k->not_whole[0] = k->not_whole[1] = 0;
            blank(s);
            if (*s->at != '[') {
                skip_value(s, 8u);
            } else {
                ++s->at;
                if (!eat(s, ']'))
                    while (!s->bad) {
                        blank(s);
                        char c = *s->at;
                        int v = 0, whole = 0;
                        if (c == '-' || (c >= '0' && c <= '9')) whole = number_in(s, &v);
                        else skip_value(s, 8u);
                        if (k->count < (u32)MOST) {
                            k->values[k->count] = whole ? v : 0;
                            if (!whole) k->not_whole[k->count >> 5] |= 1u << (k->count & 31u);
                            ++k->count;
                        }
                        if (eat(s, ',')) continue;
                        if (!eat(s, ']')) s->bad = 1;
                        break;
                    }
            }
        } else if (plain && same_name(key, "lfo")) {
            blank(s);
            char c = *s->at;
            int v = 0, whole = 0;
            if (c == '-' || (c >= '0' && c <= '9')) whole = number_in(s, &v);
            else skip_value(s, 8u);
            k->has_lfo = (u32)whole;
            k->lfo = whole ? v : 0;
        } else {
            skip_value(s, 8u);
        }
        if (eat(s, ',')) continue;
        if (!eat(s, '}')) s->bad = 1;
        break;
    }
    k->present = !s->bad && named;
}

extern "C" void op1f_more_member_taken(unsigned place, const char* text) {
    if (place >= (u32)PLACES) return;
    owe(1u << place, 0u);                                                           // the loaded member stands: no write of the ride before it
    if (place < (u32)MASTER) lfo_choice[place] = 0;                                 // nor its LFO choice: the member's "lfo" comes with its values
    Kept got[2];
    got[0].present = got[1].present = 0;
    if (text != 0 && *text != 0) {
        Scan s = {text, 0};
        if (!eat(&s, '{')) s.bad = 1;
        else if (!eat(&s, '}'))
            while (!s.bad) {
                char key[16];
                int plain = string_in(&s, key, sizeof key);
                if (!eat(&s, ':')) s.bad = 1;
                if (s.bad) break;
                u32 which = plain && same_name(key, "engine") ? 0u : plain && same_name(key, "effect") ? 1u : 2u;
                if (which < 2u) part_in(&s, &got[which]);
                else skip_value(&s, 8u);
                if (eat(&s, ',')) continue;
                if (!eat(&s, '}')) s.bad = 1;
                break;
            }
        blank(&s);
        if (!s.bad && *s.at != 0) s.bad = 1;
        if (s.bad) {
            got[0].present = got[1].present = 0;
            op1f_log(1, LOG_FILE, 3, "more values: the member \"op1f_more\" at place %u is not in order: taken as none", place);
        }
    }
    for (u32 which = 0; which < 2u; ++which) {
        if (!valid(place, which)) continue;
        u32 i = part_of(place, which);
        Kept* k = &kept[i];
        if (got[which].present) {
            for (u32 c = 0; c < 16u; ++c) k->name[c] = got[which].name[c];
            k->count = got[which].count;
            k->not_whole[0] = got[which].not_whole[0];
            k->not_whole[1] = got[which].not_whole[1];
            for (u32 v = 0; v < k->count; ++v) k->values[v] = got[which].values[v];
            k->lfo = got[which].lfo;
            k->has_lfo = got[which].has_lfo && !(which == 1u && valid(place, 0u) && got[0].present && got[0].has_lfo);   // one part: the engine's
            k->present = 1;
        } else {
            k->present = 0;
            k->has_lfo = 0;
        }
        // A ride of the part's name takes the values at once (the sound rides what it rode); any other waits for its
        // unit's next ride, the text the kept part's until then (the ride before the load's values stay as they are).
        const Part* p = &parts[i];
        const void* t = p->table;
        if (t != 0 && k->present && same_name(k->name, ((const Op1fKindHead*)t)->name)) {
            publish(i, t, p->params, p->count, 1u);
            taken[i] = 0;
        } else {
            taken[i] = 1;
        }
    }
}

// ---------------------------------------------------------------- the audio thread

extern "C" unsigned op1f_more_hand(unsigned place, unsigned which, const void* table, unsigned tick, int* out) {
    if (table == 0 || out == 0 || !valid(place, which)) return 0;
    u32 i = part_of(place, which);
    // Base 65: the part's LFO moves since its last hand, of this ride, taken whole; the part's cleared.
    u32 lfo_count = 0, lfo_at[LFO_SOURCES];
    int lfo_move[LFO_SOURCES];
    if (i < (u32)WAVE_PARTS) {
        LfoMoves* l = &lfo_moves[i];
        u32 c = l->count > (u32)LFO_SOURCES ? (u32)LFO_SOURCES : l->count;
        for (u32 e = 0; e < c; ++e)
            if (l->at[e].table == table) {
                lfo_at[lfo_count] = l->at[e].index;
                lfo_move[lfo_count] = l->at[e].move16;
                ++lfo_count;
            }
        l->count = 0;
    }
    const Part* p = &parts[i];
    if (p->table != table) return 0;
    u32 n = p->count;
    const Op1fParam* params = p->params;
    if (n == 0 || n > (u32)MOST || params == 0) return 0;
    Move* m = i < (u32)WAVE_PARTS ? &moves[i] : 0;
    u32 moved = m != 0 && m->move_table == table && m->move_tick == tick;
    if (m != 0 && which == 0) m->hand_tick = tick + 1u;
    Heard* h = &heard[i];
    u32 seq = h->seq + 1u;
    h->seq = seq;                                                                   // odd: being written
    h->table = table;
    for (u32 k = 0; k < n; ++k) {
        int low = params[k].low;
        u32 span = (u32)params[k].high - (u32)low;                                  // at most 65535
        int r = (int)p->set[k];                                                     // the value less its low
        if (moved) {
            int o = (int)m->offset[k];
            r = (m->down[k >> 5] & (1u << (k & 31u))) ? r - o : r + o;
        }
        for (u32 e = 0; e < lfo_count; ++e)                                         // move16 * span fits in 32 bits
            if (lfo_at[e] == k) r += (lfo_move[e] * (int)span) >> 15;
        r = r < 0 ? 0 : (u32)r > span ? (int)span : r;
        int v = (int)((u32)low + (u32)r);
        out[k] = v;
        h->values[k] = (u16)r;
    }
    h->stamp = cycles_now();
    h->live = 1;
    h->seq = seq + 1u;                                                              // even: whole
    return n;
}

extern "C" unsigned op1f_more_wave_in(unsigned place, unsigned which, unsigned tick, int* values, int* low, int* high) {
    if (place >= (u32)MASTER || which > 1u) return 0;
    u32 i = part_of(place, which);
    Move* m = &moves[i];
    const Part* p = &parts[i];
    const void* table = p->table;
    u32 n = table != 0 ? p->count : 0u;
    const Op1fParam* params = p->params;
    m->handed_count = 0;
    m->handed_table = table;
    m->handed_tick = tick;
    if (n == 0 || n > (u32)MOST || params == 0 || values == 0 || low == 0 || high == 0) return 0;
    for (u32 k = 0; k < n; ++k) {
        values[k] = value_at(p, k);
        low[k] = params[k].low;
        high[k] = params[k].high;
    }
    m->handed_count = n;
    return n;
}

extern "C" void op1f_more_wave_out(unsigned place, unsigned which, const int* values) {
    if (place >= (u32)MASTER || which > 1u) return;
    u32 i = part_of(place, which);
    Move* m = &moves[i];
    const Part* p = &parts[i];
    u32 n = m->handed_count;
    const void* table = m->handed_table;
    m->handed_count = 0;
    m->move_table = 0;
    if (n == 0 || values == 0 || p->table != table || p->count != n || p->params == 0) return;
    const Op1fParam* params = p->params;
    u32 down[2] = {0, 0}, any = 0;
    for (u32 k = 0; k < n; ++k) {
        int was = value_at(p, k), now = held(values[k], params[k].low, params[k].high);
        u32 o = now < was ? (u32)was - (u32)now : (u32)now - (u32)was;
        if (now < was) down[k >> 5] |= 1u << (k & 31u);
        m->offset[k] = (u16)o;
        any |= o;
    }
    m->down[0] = down[0];
    m->down[1] = down[1];
    if (any == 0) return;
    if (which == 1u) {
        m->move_tick = m->handed_tick;                                              // the process later in this block
    } else {
        if (m->hand_tick == 0) return;                                              // no render yet: nothing to key on
        m->move_tick = m->hand_tick;                                                // the renders after the last one
    }
    m->move_table = table;
}

static void lfo_copy(LfoMove* to, const LfoMove* from) {
    to->source = from->source;
    to->table = from->table;
    to->index = from->index;
    to->move16 = from->move16;
}

// Base 65: an LFO's move kept for the part's next hand, last in the order: the source's older move taken out first, or
// the oldest when four sources are kept already.
extern "C" void op1f_more_lfo_move(unsigned place, unsigned which, const void* source, unsigned index, int move16) {
    if (place >= (u32)MASTER || which > 1u || index >= (u32)MOST) return;
    u32 i = part_of(place, which);
    LfoMoves* l = &lfo_moves[i];
    u32 n = l->count > (u32)LFO_SOURCES ? (u32)LFO_SOURCES : l->count;
    u32 out = n;
    for (u32 e = 0; e < n; ++e)
        if (l->at[e].source == source) {
            out = e;
            break;
        }
    if (out == n && n == (u32)LFO_SOURCES) out = 0;
    if (out < n) {
        for (u32 e = out; e + 1u < n; ++e) lfo_copy(&l->at[e], &l->at[e + 1u]);
        --n;
    }
    LfoMove* to = &l->at[n];
    to->source = source;
    to->table = parts[i].table;
    to->index = index;
    to->move16 = held(move16, -32768, 32767);
    l->count = n + 1u;
}

// ---------------------------------------------------------------- the helpers

static int slot_of(const Op1fCard* card) {
    u32 seen_count = op1f_cards_2.count > (u32)CARDS ? (u32)CARDS : op1f_cards_2.count;
    if (card == 0) return -1;
    for (u32 i = 0; i < seen_count; ++i)
        if (op1f_cards_2.slots[i].card == card) return op1f_cards_verdict(i) == 0 ? (int)i : -1;
    return -1;
}

static int from_frame(int slot) {
    return op1f_cards_calling() == (u32)slot + 1u;
}

// The helpers' common checks past the card and the thread: the part and the ask's table, or an answer below 0.
static int helper_part(int slot, u32 ask, u32 place, u32 index, u32 display, u32* part) {
    const Op1fCard* card = op1f_cards_2.slots[slot].card;
    if (card->bytes < (u32)CARD_4_BYTES || card->asks == 0 || ask >= card->ask_count || ask >= (u32)ASKS) return OP1F_BAD_NAME;
    u32 kind = kind_of_ask(card->asks[ask].kind);
    if (kind == (u32)KINDS) return OP1F_BAD_NAME;
    u32 fits = kind == (u32)KIND_ENGINE ? place < (u32)DRUM : kind == (u32)KIND_DRUM ? place >= (u32)DRUM && place < (u32)MASTER
             : place <= (u32)MASTER;
    if (!fits) return OP1F_BAD_NAME;
    u32 n = verdict((u32)slot, ask, kind, display);
    if (n == 0 || index >= n) return OP1F_BAD_NAME;
    u32 i = part_of(place, kind == (u32)KIND_EFFECT ? 1u : 0u);
    if (parts[i].table != card->asks[ask].what) return OP1F_NOT_HERE;
    *part = i;
    return 0;
}

extern "C" int op1f_more_get(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out) {
    int slot = slot_of(card);
    if (slot < 0) return OP1F_BAD_NAME;
    u32 display = from_frame(slot);
    if (!display && !op1f_cards_inside(card)) return OP1F_NOT_NOW;
    u32 i = 0;
    int answer = helper_part(slot, ask, place, index, display, &i);
    if (answer != 0) return answer;
    if (out == 0) return OP1F_BAD_NAME;
    *out = value_at(&parts[i], index);
    return 0;
}

extern "C" int op1f_more_heard(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out) {
    int slot = slot_of(card);
    if (slot < 0) return OP1F_BAD_NAME;
    u32 display = from_frame(slot);
    if (!display && !op1f_cards_inside(card)) return OP1F_NOT_NOW;
    u32 i = 0;
    int answer = helper_part(slot, ask, place, index, display, &i);
    if (answer != 0) return answer;
    if (out == 0) return OP1F_BAD_NAME;
    const Part* p = &parts[i];
    const Heard* h = &heard[i];
    const void* table = p->table;
    for (u32 tries = 0; tries < (u32)HEARD_TRIES; ++tries) {
        u32 seq = h->seq;
        const void* t = h->table;
        u32 live = h->live, stamp = h->stamp, v = h->values[index];
        if ((seq & 1u) != 0 || h->seq != seq) continue;                             // a hand came between: read again
        if (live && t == table && cycles_now() - stamp <= HEARD_CYCLES) {
            *out = (int)((u32)p->params[index].low + v);
            return 0;
        }
        break;
    }
    *out = value_at(p, index);
    return 0;
}

extern "C" int op1f_more_set(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int value) {
    int slot = slot_of(card);
    if (slot < 0) return OP1F_BAD_NAME;
    if (!from_frame(slot)) return OP1F_NOT_NOW;
    u32 i = 0;
    int answer = helper_part(slot, ask, place, index, 1u, &i);
    if (answer != 0) return answer;
    Part* p = &parts[i];
    int low = p->params[index].low, high = p->params[index].high;
    u16 word = (u16)((u32)held(value, low, high) - (u32)low);
    if (p->set[index] == word) return 0;
    p->set[index] = word;                                                           // one store: the next block hands it
    owe(1u << place, 1u);                                                           // the member written once, at the next frame
    return 0;
}

// ---------------------------------------------------------------- base 65: the LFO choice

extern "C" unsigned op1f_more_lfo_get(unsigned place) {
    return place < (u32)MASTER ? lfo_choice[place] : 0u;
}

extern "C" unsigned op1f_more_lfo_count(unsigned place, unsigned which, const Op1fParam** values) {
    if (values != 0) *values = 0;
    if (!valid(place, which)) return 0;
    const Part* p = &parts[part_of(place, which)];
    const void* table = p->table;                                                   // written last, cleared first
    if (table == 0) return 0;
    BARRIER();
    u32 n = p->count;
    const Op1fParam* params = p->params;
    BARRIER();
    if (p->table != table || n == 0 || n > (u32)MOST || params == 0) return 0;      // a ride told between: none this time
    if (values != 0) *values = params;
    return n;
}

extern "C" int op1f_more_lfo_set(unsigned place, unsigned choice) {
    if (place >= (u32)MASTER || choice > (u32)OP1F_LFO_MORE_LAST) return OP1F_BAD_VALUE;
    if (choice != 0 && lfo_index(choice) >= op1f_more_lfo_count(place, lfo_which(choice), 0)) return OP1F_BAD_VALUE;
    if (choice != 0) kept[2u * place].has_lfo = kept[2u * place + 1u].has_lfo = 0;   // one part a place: a kept part's goes
    if (lfo_choice[place] == choice) return 0;
    lfo_choice[place] = choice;                                                     // one store
    owe(1u << place, 1u);
    return 0;
}

extern "C" int op1f_more_lfo_drop(unsigned place, unsigned choice) {
    if (place >= (u32)MASTER || choice == 0) return 0;
    return (int)lfo_swap(place, choice, 0u, 1u);
}

extern "C" int op1f_lfo_more_get(const Op1fCard* card, unsigned place, unsigned* choice) {
    int slot = slot_of(card);
    if (slot < 0) return OP1F_BAD_NAME;
    if (!from_frame(slot) && !op1f_cards_inside(card)) return OP1F_NOT_NOW;
    if (place >= (u32)MASTER || choice == 0) return OP1F_BAD_NAME;
    *choice = lfo_choice[place];
    return 0;
}

extern "C" int op1f_lfo_more_set(const Op1fCard* card, unsigned place, unsigned choice) {
    int slot = slot_of(card);
    if (slot < 0) return OP1F_BAD_NAME;
    if (!from_frame(slot) && !op1f_cards_inside(card)) return OP1F_NOT_NOW;
    if (place >= (u32)MASTER) return OP1F_BAD_NAME;
    if (choice != 0 && LFO_FITS_HERE && !LFO_FITS(place, choice)) return OP1F_BAD_VALUE;   // not the place's LFO now: the frame would drop it
    return op1f_more_lfo_set(place, choice);
}

// ---------------------------------------------------------------- the frame

extern "C" void op1f_more_frame() {
    if (LFO_FRAME_HERE) LFO_FRAME();                                                // base 65: the LFO page's choices checked first
    u32 now = cycles_now(), old[2] = {0, 0};
    for (u32 i = 0; i < (u32)PARTS; ++i)
        if (heard[i].live && now - heard[i].stamp > HEARD_CYCLES) old[i >> 5] |= 1u << (i & 31u);
    if (old[0] | old[1]) {
        u32 mask;
        MASK_OFF(mask);
        now = cycles_now();
        for (u32 i = 0; i < (u32)PARTS; ++i)
            if ((old[i >> 5] & (1u << (i & 31u))) && now - heard[i].stamp > HEARD_CYCLES) heard[i].live = 0;
        MASK_ON(mask);
    }
    u32 due = owed;
    for (u32 place = 0; due != 0 && place < (u32)PLACES; ++place)
        if (due & (1u << place)) tell_keeps(place);
}
