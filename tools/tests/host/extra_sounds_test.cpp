// Host test of the base's extra sounds (module/build_b59_extra.cpp, base 59), the packs' side only: a pack's ring of
// lost records that overflowed, read. The read answers one record OP1F_EXTRA_MISSED and stops the pack as
// op1f_extra_stop stops it, so that the header's "take every note of yours as ended" holds: its held notes marked to be
// ended at their extra's next swap, its queued and waiting note ons taken back, nothing it queued after the read. The
// render runs the firmware's own code and is never called here; the audio side's own functions (lose, held_on,
// take_stops) stand for it. Also the engines' pool swapped by parts (pool_set, pool_in, pool_out on the PC's own
// arrays): the parts by engine type and layers, each word in or out as it should be, the live words all back after. And
// the swap's hot record (struct Hot, in L2 on the unit; a static record here): its layout, its emptying over garbage, the
// pool exchanged through its stores. And the room the guard gives a note on (room_of, room_for): by the extra's cost a
// voice, its floor and its most. And a build's gate and room (may_build, build_takes, build_room) with the note loop
// itself (take_notes), its note functions and firmware words stood in for.
// Built for a 32-bit target (the card header holds four-byte addresses), once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/extra_sounds_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_extra_sounds.py runs it. VERBOSE=1 prints the base's lines.
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#define __attribute__(x)                                // Visual Studio's compiler has no weak names: the harness defines them
#endif
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../../../module/build_r6e_card.h"

typedef unsigned int u32;
static int log_lines, masks_open;
static bool verbose = getenv("VERBOSE") != 0;
extern "C" void op1f_log(int level, const char*, int, const char* format, ...) {
    ++log_lines;
    char line[300];
    va_list a; va_start(a, format); vsnprintf(line, sizeof line, format, a); va_end(a);
    if (verbose) fprintf(stderr, "[%d] %s\n", level, line);
}
extern "C" unsigned op1f_mask() { ++masks_open; return 0x55u; }
extern "C" void op1f_unmask(unsigned was) { if (was == 0x55u) --masks_open; }
extern "C" int op1f_memory_more(unsigned, unsigned, const char*) { return 0; }
extern "C" void* op1f_memory_block(int) { return 0; }
extern "C" const char* op1f_memory_refusal() { return ""; }
extern "C" unsigned op1f_engines_rides(unsigned) { return 0; }
extern "C" unsigned op1f_engines_extra_may(unsigned, unsigned) { return 1; }
extern "C" void op1f_engines_extra_building(unsigned) {}
extern "C" unsigned op1f_engines_twice(unsigned) { return 0; }
extern "C" unsigned op1f_engines_twice_set(const Op1fCard*, const char*) { return 0; }
extern "C" unsigned op1f_effects_extra_dry(unsigned) { return 0; }
static unsigned mock_drum_rides[8];
extern "C" unsigned op1f_drum_voices_rides(unsigned slot) { return slot < 8 ? mock_drum_rides[slot] : 0; }
extern "C" volatile u32 op1f_door_installing;
volatile u32 op1f_door_installing;
extern "C" u32 mock_cycles;
u32 mock_cycles;
// The note loop's stand-ins (take_notes): the note functions counted, the list's count, the drum's octaves, the velocity.
static u32 mock_ons, mock_offs;
extern "C" void mock_note_on(u32, u32, u32, u32) { ++mock_ons; }
extern "C" void mock_note_off(u32, u32, u32, u32) { ++mock_offs; }
extern "C" void mock_drum_on(u32, u32, u32, u32, int) { ++mock_ons; }
extern "C" void mock_drum_off(u32, u32, u32, u32) { ++mock_offs; }
extern "C" u32 mock_list_count, mock_drum_octave[8];
u32 mock_list_count, mock_drum_octave[8];
extern "C" unsigned char mock_last_velocity;
unsigned char mock_last_velocity;
// The tails' stand-ins (a sound that goes first): the synth's six voice records, the list's entries, the active bytes.
extern "C" u32 mock_records[30], mock_list[32 * 5];
u32 mock_records[30], mock_list[32 * 5];
extern "C" unsigned char mock_active[8];
unsigned char mock_active[8];
// The drum's: its eight voices' active bytes, engine objects and keys, its slots' key records, the release steps.
extern "C" u32 mock_drum_objects[8], mock_drum_keys[8], mock_key_records[8 * 192], mock_releases[128];
u32 mock_drum_objects[8], mock_drum_keys[8], mock_key_records[8 * 192], mock_releases[128];
extern "C" unsigned char mock_drum_active[8];
unsigned char mock_drum_active[8];

#include "../../../module/build_b59_extra.cpp"

// guard_block reads the last block's time at BLOCK_TOOK, a word of the firmware's with no stand-in: the harness gives
// that page memory of its own (Visual Studio's build: VirtualAlloc at 0x08010000; emscripten's: its linear memory, which
// tools/tests/test_extra_sounds.py asks 256 MiB of). 1 when the word may be read and written.
#ifdef _MSC_VER
extern "C" __declspec(dllimport) void* __stdcall VirtualAlloc(void*, size_t, unsigned long, unsigned long);
#endif
static int map_block_took() {
#if defined(_MSC_VER)
    static void* got = VirtualAlloc((void*)(size_t)0x08010000u, 0x10000u, 0x3000u, 0x04u);   // reserved and committed, read and write
    return got == (void*)(size_t)0x08010000u && BLOCK_TOOK >= 0x08010000u && BLOCK_TOOK + 4u <= 0x08020000u;
#elif defined(__EMSCRIPTEN__)
    return 1;
#else
    return 0;
#endif
}

// A waiting entry put on extra `i`'s list for `pack` as the routing puts it: `velocity` 0 a note off.
static void wait_raw(u32 i, u32 pack, u32 note, u32 velocity);
// The build itself stood for: the factory and the layers leave extra `x` holding what `key` names.
static void set_up(Extra* x, const BuildKey& key) {
    x->type = key.type;
    x->ride = key.ride;
    x->fx_word = key.fx_word;
    x->lfo_word = key.lfo_word;
    x->dry = key.dry;
}
// What run_extra keeps after a build of `sound` that set up `key` and took `cost`.
static void keep_build(u32 sound, u32 cost, const BuildKey& key) {
    build_cost[sound].cost = cost;
    build_cost[sound].key = key;
}

static int failures;
#define CHECK(c) do { if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static Op1fCard card(const char* name) { Op1fCard c; memset(&c, 0, sizeof c); strncpy(c.name, name, 16); return c; }

// The audio side's routing stood in for: extra `i` on `sound`, sounding, with `note` held for `pack`.
static void hold(u32 i, u32 sound, u32 note, u32 pack) {
    Extra* x = &extras[i];
    x->sound = sound;
    x->sounding = 1;
    held_on(x, note, pack);
}

// A held note's pack byte, or 0xff when the extra does not hold the note.
static u32 held_byte(u32 i, u32 note) {
    const Extra* x = &extras[i];
    for (u32 k = 0; k < x->held_count; ++k)
        if (x->held_note[k] == note) return x->held_pack[k];
    return 0xffu;
}

// A note on put on extra `i`'s waiting list for `pack` (as the routing puts it).
static void wait_on(u32 i, u32 pack, u32 note) {
    Extra* x = &extras[i];
    x->wait[x->wait_head & (WAIT - 1)] = (pack << PACK_SHIFT_W) | (note << 8) | 100u;
    x->wait_head = x->wait_head + 1u;
}
static void wait_raw(u32 i, u32 pack, u32 note, u32 velocity) {
    Extra* x = &extras[i];
    x->wait[x->wait_head & (WAIT - 1)] = (pack << PACK_SHIFT_W) | (note << 8) | velocity;
    x->wait_head = x->wait_head + 1u;
}

static u32 wait_entry(u32 i, u32 at) { return extras[i].wait[at & (WAIT - 1)]; }

static void fresh() {
    for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i) {
        empty_extra(i);
        extras[i].sound = NO_SOUND;
        extras[i].wait_head = extras[i].wait_tail = 0;
    }
    for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i)             // a waiter's side, which empty_extra keeps
        extras[i].tail_credit = extras[i].tail_fresh = extras[i].tail_wait = extras[i].tail_since = extras[i].tail_at = 0;
    begun = 1;
    queue_head = queue_tail = 0;
    for (u32 p = 0; p < (u32)PACKS; ++p) {
        lost_head[p] = lost_tail[p] = 0;
        lost_dropped[p] = 0;
        stop_done[p] = stop_seq[p];
    }
    stops_taken = stops;
}

int main() {
    Op1fCard a = card("duet"), b = card("other");
    CHECK(op1f_extra_join(&a) == 1);
    CHECK(op1f_extra_join(&b) == 1);
    const u32 A = pack_of(&a), B = pack_of(&b);
    CHECK(A == 0 && B == 1);
    Op1fExtraLost r;

    // 1. More than 16 records unread, a note still held, a note on waiting on an extra and one on the queue: the read
    // answers MISSED, and the pack's notes are let go as op1f_extra_stop lets them go.
    fresh();
    hold(0, 1, 60, A);                                      // synth sound 2, note 60: held by the pack
    hold(0, 1, 64, B);                                      // the other pack's note on the same extra: it stays
    hold(1, 9, 55, A);                                      // a drum sound's key: held by the pack
    wait_on(1, A, 57);                                      // a note on waiting on the extra
    CHECK(op1f_extra_note_on(&a, 1, 62, 90) == 1);          // a note on on the queue, before the read
    for (u32 n = 0; n < 20u; ++n) lose(A, 1, 40u + n, OP1F_EXTRA_LET_GO, WHY_BUDGET);
    CHECK(lost_head[A] - lost_tail[A] == 20u);
    u32 seq = stop_seq[A], all = stops;
    CHECK(op1f_extra_lost(&a, &r) == 1);
    CHECK(r.how == (u32)OP1F_EXTRA_MISSED && r.sound == 0 && r.note == 0 && r.why == 0);
    CHECK(lost_dropped[A] == 4u);
    CHECK(lost_head[A] - lost_tail[A] == 16u);
    CHECK(stop_seq[A] == seq + 1u && stops == all + 1u);    // a stop, counted as op1f_extra_stop counts one
    CHECK(stop_head[A] == queue_head);
    CHECK(stop_seq[B] == 0);
    CHECK(op1f_extra_note_on(&a, 1, 67, 90) == 1);          // a note on after the read: not the stop's
    take_stops(queue_head);                                 // the audio side's next block (render_busy)
    CHECK(held_byte(0, 60) == (A | (u32)HELD_END));         // ended at the extra's next swap, no record
    CHECK(held_byte(1, 55) == (A | (u32)HELD_END));
    CHECK(held_byte(0, 64) == B);                           // the other pack's note sounds on
    CHECK((wait_entry(1, 0) & SKIP) != 0);                  // the waiting note on taken back
    CHECK((queue[0] & SKIP) != 0);                          // the queued note on before the read taken back
    CHECK((queue[1] & SKIP) == 0);                          // the one after the read kept
    CHECK(stop_done[A] == stop_seq[A]);
    CHECK(lost_head[A] - lost_tail[A] == 16u);              // the stop told nothing
    for (u32 n = 0; n < 16u; ++n) {                         // then the 16 kept records, oldest first
        CHECK(op1f_extra_lost(&a, &r) == 1);
        CHECK(r.how == (u32)OP1F_EXTRA_LET_GO && r.note == 44u + n && r.sound == 1 && r.why == (u32)WHY_BUDGET);
    }
    CHECK(op1f_extra_lost(&a, &r) == 0);
    CHECK(stop_seq[A] == seq + 1u);                         // one stop for one MISSED

    // 2. The same notes ended by op1f_extra_stop instead: the same marks, the same counts.
    fresh();
    hold(0, 1, 60, A);
    hold(0, 1, 64, B);
    hold(1, 9, 55, A);
    wait_on(1, A, 57);
    CHECK(op1f_extra_note_on(&a, 1, 62, 90) == 1);
    seq = stop_seq[A];
    all = stops;
    CHECK(op1f_extra_stop(&a) == 1);
    CHECK(stop_seq[A] == seq + 1u && stops == all + 1u && stop_head[A] == queue_head);
    take_stops(queue_head);
    CHECK(held_byte(0, 60) == (A | (u32)HELD_END));
    CHECK(held_byte(1, 55) == (A | (u32)HELD_END));
    CHECK(held_byte(0, 64) == B);
    CHECK((wait_entry(1, 0) & SKIP) != 0);
    CHECK((queue[0] & SKIP) != 0);

    // 3. Exactly 16 records unread: no MISSED and no stop; each read answers its record.
    fresh();
    hold(0, 1, 60, A);
    for (u32 n = 0; n < 16u; ++n) lose(A, 1, 40u + n, OP1F_EXTRA_REFUSED, WHY_NO_EXTRA);
    seq = stop_seq[A];
    CHECK(op1f_extra_lost(&a, &r) == 1);
    CHECK(r.how == (u32)OP1F_EXTRA_REFUSED && r.note == 40u);
    CHECK(stop_seq[A] == seq && lost_dropped[A] == 0);
    take_stops(queue_head);
    CHECK(held_byte(0, 60) == A);                           // still held

    // 4. The other pack's overflow stops that pack alone.
    fresh();
    hold(0, 1, 60, A);
    hold(0, 1, 64, B);
    for (u32 n = 0; n < 17u; ++n) lose(B, 1, 30u + n, OP1F_EXTRA_LET_GO, WHY_BUDGET);
    CHECK(op1f_extra_lost(&a, &r) == 0);                    // nothing for this pack
    CHECK(op1f_extra_lost(&b, &r) == 1 && r.how == (u32)OP1F_EXTRA_MISSED);
    take_stops(queue_head);
    CHECK(held_byte(0, 60) == A);
    CHECK(held_byte(0, 64) == (B | (u32)HELD_END));

    // 5. A card that has not joined, and no pointer: 0, nothing stopped.
    Op1fCard c = card("stranger");
    all = stops;
    CHECK(op1f_extra_lost(&c, &r) == 0);
    CHECK(op1f_extra_lost(&a, 0) == 0);
    CHECK(stops == all);

    // 6. The pool by parts. The engine's part by type, worked out here from the strides the factories set (six objects a
    // synth type, eight a drum type) and what a type keeps past them; 0: the whole pool.
    CHECK(RANGES[POOL_RANGE].at == 0x119062d8u && RANGES[POOL_RANGE].words == (u32)POOL_WORDS);
    {
        u32 at = 0;
        for (u32 r = 0; r < (u32)POOL_RANGE; ++r) at += RANGES[r].words;
        CHECK(at == 297u);                                  // the pool's place in a store, as before
        const u32 stride[16] = { 108, 32, 100, 36, 32, 124, 168, 24, 32, 56, 72, 32, 72, 52, 0, 108 };
        const u32 past[16] = { 60 + 512, 0, 0, 32, 0, 0, 32 + 512, 0, 0, 0, 0, 1600 - 192, 0, 0, 0, 0 };
        u32 fw[POOL_WORDS], live[POOL_WORDS], extra[POOL_WORDS];
        for (u32 type = 0; type < 18u; ++type) {
            u32 objects = type == 9u || type == 10u ? 8u : 6u;
            u32 want = type < 16u && stride[type] != 0 ? (objects * stride[type] + past[type]) / 4u : 0u;
            if (type < 16u) CHECK(ENGINE_BYTES[type] / 4u == want && ENGINE_BYTES[type] % 4u == 0);
            for (u32 layers = 0; layers < 4u; ++layers) {
                u32 fx = (layers & 1u) ? 3u : (u32)NO_LAYER, lfo = (layers & 2u) ? 2u : (u32)NO_LAYER;
                pool_set(type, 0u, fx, lfo);
                u32 in[POOL_WORDS];                         // the words that must be swapped
                for (u32 i = 0; i < (u32)POOL_WORDS; ++i) {
                    u32 part = i < (u32)POOL_FX_AT ? 0u : i < (u32)POOL_MASTER_AT ? 1u : i < (u32)POOL_LFO_AT ? 2u : 3u;
                    in[i] = want == 0 ? 1u
                          : part == 0 ? (i < want ? 1u : 0u)
                          : part == 1 ? (fx != (u32)NO_LAYER ? 1u : 0u)
                          : part == 3 ? (lfo != (u32)NO_LAYER ? 1u : 0u) : 0u;
                    fw[i] = 0x10000u + i;
                    live[i] = 0xdead0000u + i;
                    extra[i] = 0x20000u + i;
                }
                u32 words = 0;
                for (u32 p = 0; p < pool_parts; ++p) {
                    words += pool_count[p];
                    CHECK(pool_at[p] + pool_count[p] <= (u32)POOL_WORDS);
                }
                pool_in(fw, live, extra);
                u32 wrong = 0, counted = 0;
                for (u32 i = 0; i < (u32)POOL_WORDS; ++i) {
                    counted += in[i];
                    if (in[i] ? (fw[i] != 0x20000u + i || live[i] != 0x10000u + i)
                              : (fw[i] != 0x10000u + i || live[i] != 0xdead0000u + i)) ++wrong;
                    if (in[i]) fw[i] ^= 0x40000u;           // the extra's render writes its words
                }
                pool_out(fw, live, extra);
                for (u32 i = 0; i < (u32)POOL_WORDS; ++i) {
                    if (fw[i] != 0x10000u + i) ++wrong;     // the live words back, every one
                    if (extra[i] != (in[i] ? (0x20000u + i) ^ 0x40000u : 0x20000u + i)) ++wrong;
                }
                CHECK(wrong == 0 && words == counted);
                if (wrong != 0 || words != counted) printf("  type %u, layers %u: %u words wrong\n", type, layers, wrong);
                if (want != 0) CHECK(words < (u32)POOL_WORDS); // never the master's part
            }
        }
        pool_set(12u, 3u, (u32)NO_LAYER, (u32)NO_LAYER);    // a slot that rides a pack's engine: the whole pool
        CHECK(pool_parts == 1 && pool_at[0] == 0 && pool_count[0] == (u32)POOL_WORDS);
        pool_set((u32)NOT_BUILT, 0u, (u32)NO_LAYER, (u32)NO_LAYER);
        CHECK(pool_parts == 1 && pool_count[0] == (u32)POOL_WORDS);
        const u32 three[3] = { 7u, 8u, 12u };
        u32 shown[3];                                       // the words a block for three types with no effect and no LFO
        for (u32 k = 0; k < 3u; ++k) {
            pool_set(three[k], 0u, (u32)NO_LAYER, (u32)NO_LAYER);
            shown[k] = pool_parts == 1 ? pool_count[0] : 0u;
        }
        CHECK(shown[0] == 36u && shown[1] == 48u && shown[2] == 108u);
        printf("pool words a block, no effect, no LFO: type 7 %u, type 8 %u, type 12 %u of %u\n", shown[0], shown[1],
               shown[2], (u32)POOL_WORDS);
    }

    // 7. The layers of a block: at a build those build_layers builds, else those the extra was built with.
    {
        Extra* x = &extras[0];
        empty_extra(0);
        CHECK(fx_this_block(x, 1u, 11u, 0u) == (u32)NO_LAYER);     // no effect type: none built, its part not swapped
        CHECK(fx_this_block(x, 1u, 4u, 1u) == (u32)NO_LAYER);      // dry under a pack's effect
        CHECK(fx_this_block(x, 1u, 10u, 0u) == 10u);
        CHECK(lfo_this_block(x, 1u, 6u) == (u32)NO_LAYER);
        CHECK(lfo_this_block(x, 1u, 5u) == 5u);
        CHECK(fx_this_block(x, 0u, 4u, 0u) == (u32)NO_LAYER && lfo_this_block(x, 0u, 2u) == (u32)NO_LAYER);   // built with none
        x->fx = 7u;
        x->lfo = 0u;
        CHECK(fx_this_block(x, 0u, 2u, 0u) == 7u && lfo_this_block(x, 0u, 4u) == 0u);
        empty_extra(0);
    }

    // 8. The swap's hot words: one record at 0x08030000 in L2 (here a static record stands in), its parts end to end and
    // each extra's apart, 32 KiB at most for four extras. Its words are garbage at a start: the first busy block's
    // emptying (empty_extra for each extra, as at begun) writes every word of each extra's store and sets its list's
    // count to 0, and touches no other extra's words. The engines' pool exchanged through the record's stores: the same
    // words in and out as through the PC's own arrays (6), and no word of the record outside the pool's place.
    {
        CHECK(HOT_AT == 0x08030000u && (HOT_AT & 31u) == 0 && HOT_AT + (u32)HOT_LIMIT <= HOT_PART_END);
        CHECK(HOT_LIMIT == 32768 && HOT_PART_END == 0x0803f000u);
        CHECK(offsetof(Hot, store_live) == 0 && offsetof(Hot, list_live) == 4u * STORE_WORDS);
        CHECK(offsetof(Hot, extra) == (u32)HOT_LIVE_BYTES && offsetof(HotExtra, list) == 4u * STORE_WORDS);
        CHECK(sizeof(HotExtra) == (u32)HOT_EXTRA_BYTES && sizeof(Hot) == (u32)HOT_LIVE_BYTES + OP1F_EXTRAS * (u32)HOT_EXTRA_BYTES);
        const u32 four = (u32)HOT_LIVE_BYTES + 4u * (u32)HOT_EXTRA_BYTES;
        CHECK(sizeof(Hot) <= (u32)HOT_LIMIT && four <= (u32)HOT_LIMIT);
        for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i)
            CHECK((const char*)&HOT->extra[i] - (const char*)HOT == (long)(HOT_LIVE_BYTES + i * HOT_EXTRA_BYTES));
        printf("hot record at 0x%08x: store_live 0 (%u), list_live %u (%u), extra i at %u + i x %u (store %u, list %u); "
               "%u bytes for %d extras, %u for 4, limit %u\n", HOT_AT, (u32)(4u * STORE_WORDS), (u32)offsetof(Hot, list_live),
               (u32)sizeof(HOT->list_live), (u32)offsetof(Hot, extra), (u32)sizeof(HotExtra), (u32)sizeof(HOT->extra[0].store),
               (u32)sizeof(HOT->extra[0].list), (u32)sizeof(Hot), (int)OP1F_EXTRAS, four, (u32)HOT_LIMIT);

        u32 ranges = 0;
        for (u32 r = 0; r < (u32)RANGE_COUNT; ++r) ranges += RANGES[r].words;
        CHECK(ranges == (u32)STORE_WORDS);                  // a store holds every range, end to end

        u32* words = (u32*)HOT;                             // the record's words as a start leaves them
        const u32 all = (u32)(sizeof(Hot) / 4u);
        for (u32 k = 0; k < all; ++k) words[k] = 0xa5a5a5a5u ^ k;
        for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i) extras[i].list_count = 0xa5u;
        empty_extra(0);                                     // extra 0 alone: nobody else's words
        u32 other = 0;
        for (u32 k = 0; k < all; ++k) {
            const char* at = (const char*)&words[k];
            if (at >= (const char*)HOT->extra[0].store && at < (const char*)HOT->extra[0].list) continue;
            if (words[k] != (0xa5a5a5a5u ^ k)) ++other;
        }
        CHECK(other == 0);
        for (u32 i = 1; i < (u32)OP1F_EXTRAS; ++i) empty_extra(i);
        u32 wrong = 0;
        for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i) {
            const u32* s = HOT->extra[i].store;
            for (u32 k = 0; k < (u32)STORE_WORDS; ++k) {
                u32 record = k >= (u32)RECORDS_AT && k < (u32)RECORDS_AT + 30u && (k - (u32)RECORDS_AT) % 5u == 4u;
                if (s[k] != (record ? 0x7fffu : 0u)) ++wrong;
            }
            if (extras[i].list_count != 0) ++wrong;         // the list: no entry read before swap_out writes it
        }
        CHECK(wrong == 0);

        u32 at = 0;                                         // the pool's place in a store
        for (u32 r = 0; r < (u32)POOL_RANGE; ++r) at += RANGES[r].words;
        u32 fw[POOL_WORDS];
        const u32 types[4] = { 0u, 7u, 12u, 18u };          // 18: no table entry, the whole pool
        u32 cases = 0;
        for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i)
            for (u32 t = 0; t < 4u; ++t)
                for (u32 layers = 0; layers < 4u; ++layers) {
                    u32 fx = (layers & 1u) ? 3u : (u32)NO_LAYER, lfo = (layers & 2u) ? 2u : (u32)NO_LAYER;
                    pool_set(types[t], 0u, fx, lfo);
                    u32 in[POOL_WORDS] = {};
                    for (u32 p = 0; p < pool_parts; ++p)
                        for (u32 k = pool_at[p]; k < pool_at[p] + pool_count[p]; ++k) in[k] = 1u;
                    for (u32 k = 0; k < all; ++k) words[k] = 0x50000000u + k;
                    for (u32 k = 0; k < (u32)POOL_WORDS; ++k) fw[k] = 0x10000u + k;
                    u32* live = HOT->store_live + at;
                    u32* extra = HOT->extra[i].store + at;
                    const u32 live_at = (u32)(live - words), extra_at = (u32)(extra - words);
                    pool_in(fw, live, extra);
                    u32 bad = 0;
                    for (u32 k = 0; k < (u32)POOL_WORDS; ++k) {
                        if (in[k] ? (fw[k] != 0x50000000u + extra_at + k || live[k] != 0x10000u + k)
                                  : (fw[k] != 0x10000u + k || live[k] != 0x50000000u + live_at + k)) ++bad;
                        if (in[k]) fw[k] ^= 0x40000u;       // the extra's render writes its words
                    }
                    pool_out(fw, live, extra);
                    for (u32 k = 0; k < all; ++k) {         // the record: only the extra's swapped words changed
                        u32 want = 0x50000000u + k;
                        if (k >= extra_at && k < extra_at + (u32)POOL_WORDS && in[k - extra_at]) want ^= 0x40000u;
                        else if (k >= live_at && k < live_at + (u32)POOL_WORDS && in[k - live_at]) want = 0x10000u + (k - live_at);
                        if (words[k] != want) ++bad;
                    }
                    for (u32 k = 0; k < (u32)POOL_WORDS; ++k)
                        if (fw[k] != 0x10000u + k) ++bad;   // the live words back, every one
                    CHECK(bad == 0);
                    if (bad) printf("  hot record, extra %u, type %u, layers %u: %u words wrong\n", i, types[t], layers, bad);
                    ++cases;
                }
        CHECK(cases == 16u * OP1F_EXTRAS);
        for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i) empty_extra(i);
    }

    // 9. The room of a note on (room_of, room_for): an extra that rendered in the last block, sounds and is not fading
    // asks its render's cost a voice sounding, held between OP1F_EXTRA_ROOM_LEAST and the guard's room; any other note
    // on asks the guard's room whole. The reciprocals are 4096 / voices rounded up: never under the true quotient, at
    // most cost / 4096 + 1 over it, and the product in 32 bits up to a cost of 1,000,000. The active bytes counted.
    {
        CHECK(guard_room == (u32)OP1F_EXTRA_ROOM && OP1F_EXTRA_ROOM == 60000 && OP1F_EXTRA_ROOM_LEAST == 8000);
        Extra* x = &extras[0];
        empty_extra(0);
        x->sound = 1;
        x->sounding = 1;
        x->voices = 6;                                      // dsynth: all six voice bytes for one note
        u32 six = room_of(x, 132000u, 0u);
        CHECK(six >= 22000u && six <= 22000u + 132000u / 4096u + 1u);
        u32 base = 450000u;                                 // a heavy block: the share fits under the budget, the flat room not
        CHECK(base + six <= (u32)OP1F_EXTRA_BUDGET && base + guard_room > (u32)OP1F_EXTRA_BUDGET);
        x->voices = 1;                                      // phase, one voice
        u32 one = room_of(x, 60000u, 0u);
        CHECK(one == 60000u);
        x->voices = 2;                                      // phase, two voices
        u32 two = room_of(x, 87500u, 0u);
        CHECK(two == 43750u);
        x->voices = 1;
        u32 ceiling = room_of(x, 200000u, 0u);              // one costly voice: never more than the guard's room
        CHECK(ceiling == guard_room);
        x->voices = 6;
        u32 least = room_of(x, 30000u, 0u);                 // 5,000 a voice: held at the floor
        CHECK(least == (u32)OP1F_EXTRA_ROOM_LEAST);
        CHECK(room_of(x, 132000u, 1u) == (u32)OP1F_EXTRA_BUILD_ROOM);   // built in this block: a build's room (case 10)
        CHECK(room_of(x, 0u, 0u) == guard_room);            // did not render in the last block
        x->fade = FADE_RING;
        CHECK(room_of(x, 132000u, 0u) == guard_room);       // fading
        x->fade = FADE_NONE;
        x->voices = 0;
        CHECK(room_of(x, 132000u, 0u) == guard_room);       // no voice sounding: a list entry alone
        x->sounding = 0;
        x->voices = 6;
        u32 idle = room_of(x, 132000u, 0u);                 // idle or only ringing
        CHECK(idle == guard_room);
        x->sounding = 1;
        guard_room = 5000u;                                 // a test build's room under the floor: the room is never more
        CHECK(room_of(x, 132000u, 0u) == 5000u && room_of(x, 30000u, 0u) == 5000u);
        guard_room = OP1F_EXTRA_ROOM;
        x->render_last = 132000u;
        empty_extra(0);
        CHECK(x->render_last == 0 && x->voices == 0);       // an emptied extra's next note asks the whole room
        x->sound = NO_SOUND;

        u32 bad = 0, over_most = 0;
        for (u32 v = 1; v <= 8u; ++v) {
            CHECK(ROOM_RECIPROCAL[v] == (4096u + v - 1u) / v);
            for (u32 cost = 64000u; cost <= 1000000u; cost += 997u) {   // over 8 x the floor: no floor
                u32 q = cost / v, r = room_for(cost, v, 0xffffffffu);
                if (r < q || r > q + cost / 4096u + 1u) ++bad;
                if (r - q > over_most) over_most = r - q;
            }
            u32 top = room_for(1000000u, v, 0xffffffffu);
            if (top < 1000000u / v || top > 1000000u / v + 245u) ++bad;   // the largest product: no overflow
            if (room_for(4000000u, v, 0xffffffffu) != top) ++bad;           // a cost above it is taken as 1,000,000
        }
        CHECK(bad == 0);
        CHECK(room_for(132000u, 0u, 777u) == 777u && room_for(132000u, 9u, 777u) == 777u);
        CHECK(bytes_set(0u) == 0 && bytes_set(0x01000000u) == 1u && bytes_set(0x01010101u) == 4u && bytes_set(0x00ff00ffu) == 2u);
        printf("room of a note on: dsynth six voices 132000 -> %u, phase one voice 60000 -> %u, two 87500 -> %u, "
               "one at 200000 -> %u, six at 30000 -> %u, idle -> %u; over the quotient at most %u\n",
               six, one, two, ceiling, least, idle, over_most);
    }

    // 10. A build, through its gate (may_build: one build a block, build_takes: its first note on must find the build's
    // room) and the note loop itself (take_notes, with the stand-ins). build_now cleared stands for a new block (the
    // guard's guard_block reads the firmware's time and does not run here); set_up stands for the build itself (the
    // factory and the layers leave the extra holding what they set up), and build_now set for run_extra's taking of
    // the block's one build once the line pool has let it go on. A build refused builds nothing and tells the pack
    // (WHY_BUDGET); a note taken back or a note off ahead of the first note on starts no build; a known build cost is
    // asked (a synth's or a drum's), 186,000 when unknown or when the engine changed since, at most half the budget;
    // the notes after a build's first ask the guard's room each; a second build in a block waits a block, its notes
    // kept (an on and its off still pair up), then plays; a note on an extra that sounds keeps its voice's share.
    {
        CHECK(guard_budget == (u32)OP1F_EXTRA_BUDGET && guard_room == (u32)OP1F_EXTRA_ROOM && OP1F_EXTRA_BUILD_ROOM == 186000);
        CHECK(OP1F_EXTRA_BUDGET == 500000 && OP1F_EXTRA_CUT == 540000);
        for (u32 s = 0; s < 16u; ++s) CHECK(build_cost[s].cost == 0);   // no sound built yet
        Extra* a = &extras[0];
        Extra* b = &extras[1];
        empty_extra(0);
        empty_extra(1);
        a->sound = 2;                                       // synth slot 3
        b->sound = 9;                                       // drum slot 2
        const BuildKey dsynth = { 3u, 0u, 0xffffffffu, 0xffffffffu, 0u };   // dsynth, no effect, no LFO
        const BuildKey cluster = { 5u, 0u, 0xffffffffu, 0xffffffffu, 0u };  // another engine on the same slot
        const BuildKey kit = { 9u, 0u, 0xffffffffu, 0xffffffffu, 0u };      // a drum kit
        ring_cost = 0;
        mock_list_count = 0;
        mock_ons = mock_offs = 0;
        const u32 PACK = 3u;                                // its lost records, read from its ring

        // Refused: a load of 350,000 has no room for 186,000. Nothing built, the on refused and told, its off dropped.
        build_now = 0;
        room_taken = 0;
        load = 350000u;
        u32 refused_before = guard_refused, refused_all = refused, lost_before = lost_head[PACK];
        wait_on(0, PACK, 60u);
        wait_raw(0, PACK, 60u, 0u);                         // its note off
        u32 refused_build = may_build(a, 2u, dsynth);
        CHECK(refused_build == 0 && build_now == 0 && waiting(a) == 0 && room_taken == 0 && mock_ons == 0);
        CHECK(guard_refused == refused_before + 1u && refused == refused_all + 1u && a->room_last == 186000u);
        CHECK(lost_head[PACK] == lost_before + 1u);
        u32 record = lost_ring[PACK][lost_before & (LOST - 1)];
        u32 told_why = record >> 24;
        CHECK((record & 0xffu) == 2u && ((record >> 8) & 0xffu) == 60u && ((record >> 16) & 0xffu) == (u32)OP1F_EXTRA_REFUSED);
        CHECK(told_why == (u32)WHY_BUDGET && told_why == (u32)OP1F_EXTRA_WHY_LOAD);
        // Only a note taken back and a note off waiting: no build, nothing refused, nothing told.
        lost_before = lost_head[PACK];
        wait_raw(0, PACK, 59u, 100u);
        a->wait[(a->wait_head - 1u) & (WAIT - 1)] |= SKIP;   // taken back
        wait_raw(0, PACK, 61u, 0u);
        CHECK(may_build(a, 2u, dsynth) == 0 && build_now == 0 && waiting(a) == 0);
        CHECK(guard_refused == refused_before + 1u && lost_head[PACK] == lost_before);
        // A note taken back and a note off ahead of a note on: the note on decides. Under the load, it alone is refused.
        wait_raw(0, PACK, 59u, 100u);
        a->wait[(a->wait_head - 1u) & (WAIT - 1)] |= SKIP;
        wait_raw(0, PACK, 61u, 0u);
        wait_on(0, PACK, 62u);
        CHECK(may_build(a, 2u, dsynth) == 0 && waiting(a) == 0 && guard_refused == refused_before + 2u);
        CHECK(lost_head[PACK] == lost_before + 1u && ((lost_ring[PACK][lost_before & (LOST - 1)] >> 8) & 0xffu) == 62u);
        // The same with room (a load of 100,000): a note taken back and a note off alone build nothing; ahead of a note
        // on, the build goes on for the note on.
        load = 100000u;
        lost_before = lost_head[PACK];
        wait_raw(0, PACK, 59u, 100u);
        a->wait[(a->wait_head - 1u) & (WAIT - 1)] |= SKIP;
        wait_raw(0, PACK, 61u, 0u);
        CHECK(may_build(a, 2u, dsynth) == 0 && waiting(a) == 0 && lost_head[PACK] == lost_before);
        wait_raw(0, PACK, 59u, 100u);
        a->wait[(a->wait_head - 1u) & (WAIT - 1)] |= SKIP;
        wait_raw(0, PACK, 61u, 0u);
        wait_on(0, PACK, 62u);
        CHECK(may_build(a, 2u, dsynth) == 1u && waiting(a) == 3u);
        a->wait_tail = a->wait_head;                        // not built here: its notes put away
        load = 350000u;

        // Unknown cost: 186,000 for the first note, 60,000 for the next. The second extra's build in the same block
        // waits, its on and off kept.
        build_now = 0;
        room_taken = 0;
        load = 100000u;
        wait_on(0, PACK, 60u);
        wait_on(0, PACK, 64u);
        u32 first = may_build(a, 2u, dsynth);
        CHECK(first == 1u && build_now == 0 && waiting(a) == 2u);   // decided, nothing taken, the build not yet taken
        set_up(a, dsynth);
        build_now = 1;                                      // it goes on (run_extra, after the line pool)
        take_notes(a, 2u, SYNTH, 2u, room_of(a, 0u, 1u), 1u);
        u32 unknown = room_taken;
        CHECK(unknown == 186000u + 60000u && mock_ons == 2u && a->held_count == 2u);
        wait_on(1, PACK, 60u);
        wait_raw(1, PACK, 60u, 0u);                         // its note off, behind it
        refused_before = guard_refused;
        refused_all = refused;
        u32 second = may_build(b, 9u, kit);
        CHECK(second == 0 && waiting(b) == 2u && guard_refused == refused_before && refused == refused_all);
        CHECK(room_taken == unknown);
        // The next block: it is built and plays, its on then its off.
        build_now = 0;
        room_taken = 0;
        mock_ons = mock_offs = 0;
        u32 next = may_build(b, 9u, kit);
        CHECK(next == 1u);
        set_up(b, kit);
        build_now = 1;
        take_notes(b, 9u, DRUM, 1u, room_of(b, 0u, 1u), 1u);
        CHECK(room_taken == 186000u && mock_ons == 1u && mock_offs == 1u && b->held_count == 0 && waiting(b) == 0);

        // A known cost: what the last build of that sound took, with what it set up, asked by the first note.
        keep_build(2u, 150000u, dsynth);
        CHECK(build_room(2u, dsynth) == 150000u);
        build_now = 0;
        room_taken = 0;
        mock_ons = 0;
        empty_extra(0);
        for (u32 k = 0; k < 3u; ++k) wait_on(0, PACK, 60u + k);
        CHECK(may_build(a, 2u, dsynth) == 1u);
        set_up(a, dsynth);
        take_notes(a, 2u, SYNTH, 2u, room_of(a, 0u, 1u), 1u);
        u32 known = room_taken;
        CHECK(known == 150000u + 60000u + 60000u && mock_ons == 3u);
        // A drum sound's known cost, through the gate and the loop.
        keep_build(9u, 90000u, kit);
        build_now = 0;
        room_taken = 0;
        mock_ons = 0;
        empty_extra(1);
        wait_on(1, PACK, 60u);
        CHECK(may_build(b, 9u, kit) == 1u);
        set_up(b, kit);
        take_notes(b, 9u, DRUM, 1u, room_of(b, 0u, 1u), 1u);
        u32 drum = room_taken;
        CHECK(drum == 90000u && mock_ons == 1u);
        // Another engine on the slot since: the kept cost is not its, 186,000; the same for another effect, LFO or dry.
        keep_build(2u, 70000u, dsynth);
        u32 changed = build_room(2u, cluster);
        CHECK(changed == 186000u && build_room(2u, dsynth) == 70000u);
        BuildKey other = dsynth;
        other.fx_word = 0u;
        CHECK(build_room(2u, other) == 186000u);
        other = dsynth;
        other.lfo_word = 2u;
        CHECK(build_room(2u, other) == 186000u);
        other = dsynth;
        other.dry = 1u;
        CHECK(build_room(2u, other) == 186000u);
        other = dsynth;
        other.ride = 1u;
        CHECK(build_room(2u, other) == 186000u);
        build_now = 0;                                      // through the gate: a load of 330,000 takes 70,000, not 186,000
        room_taken = 0;
        load = 330000u;
        empty_extra(0);
        refused_before = guard_refused;
        wait_on(0, PACK, 60u);
        CHECK(may_build(a, 2u, cluster) == 0 && guard_refused == refused_before + 1u && a->room_last == 186000u);
        wait_on(0, PACK, 60u);
        CHECK(may_build(a, 2u, dsynth) == 1u);
        a->wait_tail = a->wait_head;
        load = 100000u;
        // At most half the budget, never under the guard's room.
        keep_build(2u, 400000u, dsynth);
        u32 capped = build_room(2u, dsynth);
        CHECK(capped == 250000u);
        keep_build(2u, 30000u, dsynth);
        CHECK(build_room(2u, dsynth) == guard_room);
        guard_room = 300000u;                               // a test build's room over half the budget: never under it
        keep_build(2u, 400000u, dsynth);
        CHECK(build_room(2u, dsynth) == 300000u);
        guard_room = OP1F_EXTRA_ROOM;
        empty_extra(0);                                     // the kept cost stays when the extra is emptied
        CHECK(build_cost[2].cost == 400000u && build_cost[2].key.type == 3u);

        // A note on an extra that sounds, not built in this block: its voice's share, each note.
        a->sounding = 1;
        a->voices = 6;
        room_taken = 0;
        load = 100000u;
        u32 share = room_of(a, 132000u, 0u);
        wait_on(0, PACK, 70u);
        wait_on(0, PACK, 72u);
        take_notes(a, 2u, SYNTH, 2u, share, 0u);
        CHECK(share >= 22000u && share <= 22000u + 132000u / 4096u + 1u && room_taken == share + share);

        for (u32 i = 0; i < 2u; ++i) {
            empty_extra(i);
            extras[i].sound = NO_SOUND;
        }
        for (u32 s = 0; s < 16u; ++s) build_cost[s].cost = 0;
        build_now = 0;
        room_taken = 0;
        load = 0;
        printf("a build: refused under a load of 350000 -> %u built, told why %u; unknown cost -> %u for two notes, a "
               "second build in the block -> %u (waits), the next block -> built; known 150000 -> %u for three notes, a "
               "drum's 90000 -> %u, another engine -> %u; 400000 -> %u; a sounding extra's note -> %u\n",
               refused_build, told_why, unknown, second, known, drum, changed, capped, share);
    }

    // 11. A drum sound that rides a drum engine that sounds (base 63) is no extra: refused as a sound whose pack engine
    // has no set of voices for an extra, before anything of the firmware's is read; dbox as before.
    mock_drum_rides[3] = 1;
    CHECK(drum_refusal(9u, 3u) == (u32)WHY_PACK_ENGINE);
    CHECK(drum_refusal(10u, 3u) == 0u);
    mock_drum_rides[3] = 0;

    // 12. A fade's end (end_fade). A cut by the guard (WHY_BUDGET) lets the extra go keeping its build (keep_extra,
    // quiet_extra): its sound and the five words its build set up kept, so that its next note is no build and asks
    // the guard's room; in its store the voices' words 0, the six voice records at their start, the two filter states
    // 0, every other word of the record as it was; its held notes told (let go) and its waiting note thrown (refused),
    // WHY_BUDGET, counted; its delay's line WIPE, then cleared by the frame side and USED again; its next render faded
    // in. A cut for an install drops it as before; a ring ended keeps it, its waiting notes too; an extra emptied with
    // its line WIPE leaves it STALE, then cleared and CLEAN.
    {
        static u32 line_words[LINE_BYTES / 4u];             // the line the frame side gave (a static buffer stands in)
        const u32 I = 2u, L = 1u, PACK = 6u, SOUND = 4u;
        const BuildKey delay = { 3u, 0u, 0u, 0xffffffffu, 0u };   // DrWave with a delay (effect type 0), no LFO
        u32 voice_words = 0, records_at = 0, filters_at = 0;     // the places in a store, from RANGES
        for (u32 r = 0; r < 3u; ++r) voice_words += RANGES[r].words;
        records_at = voice_words + RANGES[3].words;
        filters_at = records_at + RANGES[4].words;
        const u32 filter_words = RANGES[5].words + RANGES[6].words;
        CHECK(voice_words == 195u && records_at == (u32)RECORDS_AT && filters_at == 239u && filter_words == 8u);
        CHECK(voice_words == (u32)VOICE_WORDS && filters_at == (u32)FILTERS_AT && filter_words == (u32)FILTERS_WORDS);
        CHECK(RANGES[3].at == 0x84a03c4cu && RANGES[5].at == 0x84a01674u && RANGES[6].at == 0x84a0152cu);
        for (u32 l = 0; l < (u32)OP1F_EXTRA_LINES; ++l) {   // no ask of the frame side's but this line's
            lines[l].state = LINE_NONE;
            lines[l].at = 0;
            lines[l].handle = -1;
        }
        for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i) extras[i].string_handle = -1;
        u32* words = (u32*)HOT;
        const u32 all = (u32)(sizeof(Hot) / 4u);
        const u32 store_at = (u32)(HOT->extra[I].store - words);
        // An extra on sound 4, built with a delay on line L, two notes held and one waiting, its words a pattern.
        auto set = [&](u32 why) {
            fresh();
            Extra* x = &extras[I];
            for (u32 k = 0; k < all; ++k) words[k] = 0x3c000000u ^ k;
            x->sound = SOUND;
            set_up(x, delay);
            x->fx = 0u;
            x->lfo = NO_LAYER;
            for (u32 k = 0; k < (u32)PAIR_WORDS; ++k) x->pair[k] = 0x7100u + k;
            for (u32 k = 0; k < (u32)VOCODER_WORDS; ++k) x->vocoder[k] = 0x7200u + k;
            for (u32 k = 0; k < 3u; ++k) x->small[k] = 0x7300u + k;
            hold(I, SOUND, 60u, PACK);
            hold(I, SOUND, 64u, PACK);
            wait_on(I, PACK, 67u);
            x->list_count = 2u;
            x->ring_left = 40u;
            x->ring_quiet = 3u;
            x->voices = 2u;
            x->render_last = 90000u;
            x->fade = FADE_CUT;
            x->fade_why = why;
            for (u32 k = 0; k < LINE_BYTES / 4u; ++k) line_words[k] = 0x5a5a0000u ^ k;
            lines[L].state = LINE_USED;
            lines[L].at = (u32)(size_t)line_words;
            lines[L].handle = 1;
            x->line = L;
        };
        // The record of the pack's lost note at `at`: its note, how and why, as one word.
        auto told = [&](u32 at) { return lost_ring[PACK][at & (LOST - 1)] & 0xffffff00u; };
        auto record = [](u32 note, u32 how, u32 why) { return (note << 8) | (how << 16) | (why << 24); };

        // The cut by the guard.
        set(WHY_BUDGET);
        Extra* x = &extras[I];
        fx_holder[0] = I;                                   // spring held: render_busy gives it up while the extra is idle
        u32 let_before = let_go, refused_before = refused, lost_before = lost_head[PACK];
        end_fade(I, FADE_CUT);
        CHECK(x->sound == SOUND && x->type == delay.type && x->ride == delay.ride && x->fx_word == delay.fx_word &&
              x->lfo_word == delay.lfo_word && x->dry == delay.dry && x->fx == 0u && x->lfo == (u32)NO_LAYER);
        CHECK(x->pair[2] == 0x7102u && x->vocoder[180] == 0x7200u + 180u && x->small[2] == 0x7302u && fx_holder[0] == I);
        u32 cleared = 0, wrong = 0;
        for (u32 k = 0; k < all; ++k) {
            u32 want = 0x3c000000u ^ k;
            if (k >= store_at && k < store_at + (u32)STORE_WORDS) {
                u32 s = k - store_at;
                if (s < voice_words || (s >= filters_at && s < filters_at + filter_words)) want = 0;
                else if (s >= records_at && s < filters_at) want = (s - records_at) % 5u == 4u ? 0x7fffu : 0u;
                if (want != (0x3c000000u ^ k)) ++cleared;
            }
            if (words[k] != want) ++wrong;
        }
        CHECK(wrong == 0 && cleared == voice_words + RANGES[4].words + filter_words);
        CHECK(x->held_count == 0 && x->list_count == 0 && waiting(x) == 0 && x->sounding == 0 && x->ring_left == 0 &&
              x->ring_quiet == 0 && x->voices == 0 && x->render_last == 0 && x->off_note == 0);
        CHECK(x->fade == (u32)FADE_NONE && x->fade_why == (u32)WHY_BUDGET && x->fade_in == 1u);
        CHECK(lost_head[PACK] == lost_before + 3u && let_go == let_before + 1u && refused == refused_before + 1u);
        CHECK(told(lost_before) == record(67u, OP1F_EXTRA_REFUSED, WHY_BUDGET));
        CHECK(told(lost_before + 1u) == record(60u, OP1F_EXTRA_LET_GO, WHY_BUDGET));
        CHECK(told(lost_before + 2u) == record(64u, OP1F_EXTRA_LET_GO, WHY_BUDGET));
        CHECK(x->line == L && lines[L].state == (u32)LINE_WIPE);
        u32 room = room_of(x, 0u, 0u);
        CHECK(room == guard_room);                          // an idle extra already built: the guard's room, no build's
        fx_holder[0] = NO_EXTRA;
        frame_asks();                                       // the frame side: the old sound cleared, the line USED again
        u32 left = 0;
        for (u32 k = 0; k < LINE_BYTES / 4u; ++k) left |= line_words[k];
        CHECK(left == 0 && lines[L].state == (u32)LINE_USED && x->line == L && masks_open == 0);
        u32 after_frame = lines[L].state;

        // A cut for an install: dropped as before.
        set(WHY_INSTALL);
        lost_before = lost_head[PACK];
        end_fade(I, FADE_CUT);
        CHECK(x->sound == (u32)NO_SOUND && x->type == (u32)NOT_BUILT && x->line == (u32)NO_LINE && x->fade_in == 0);
        CHECK(lines[L].state == (u32)LINE_STALE && lost_head[PACK] == lost_before + 3u);
        CHECK(told(lost_before + 1u) == record(60u, OP1F_EXTRA_LET_GO, WHY_INSTALL));
        u32 install_sound = x->sound;

        // A ring ended: kept, its waiting note too, nothing told.
        set(WHY_BUDGET);
        x->sounding = 0;
        x->fade = FADE_RING;
        lost_before = lost_head[PACK];
        let_before = let_go;
        end_fade(I, FADE_RING);
        CHECK(x->sound == SOUND && x->type == delay.type && x->fx_word == delay.fx_word && waiting(x) == 1u);
        CHECK(x->held_count == 0 && x->ring_left == 0 && x->fade == (u32)FADE_NONE && x->fade_in == 1u);
        CHECK(lost_head[PACK] == lost_before && let_go == let_before);
        CHECK(HOT->extra[I].store[0] == 0 && HOT->extra[I].store[records_at + 4u] == 0x7fffu &&
              HOT->extra[I].store[voice_words] == (0x3c000000u ^ (store_at + voice_words)));
        CHECK(lines[L].state == (u32)LINE_WIPE && room_of(x, 0u, 0u) == guard_room);
        u32 ring_type = x->type;

        // Emptied with its line WIPE (another sound took it): STALE, then cleared and CLEAN.
        empty_extra(I);
        CHECK(lines[L].state == (u32)LINE_STALE && x->line == (u32)NO_LINE && x->fade_in == 0);
        for (u32 k = 0; k < LINE_BYTES / 4u; ++k) line_words[k] = 0x5a5a0000u ^ k;
        frame_asks();
        left = 0;
        for (u32 k = 0; k < LINE_BYTES / 4u; ++k) left |= line_words[k];
        CHECK(left == 0 && lines[L].state == (u32)LINE_CLEAN && masks_open == 0);

        // A kept extra is idle: never the guard's to cut, though its fade block's cost stays its cost_last. Another
        // extra that sounds at a lower cost is cut, one that only rings is the ring step's.
        set(WHY_BUDGET);
        end_fade(I, FADE_CUT);
        x->cost_last = 400000u;
        CHECK(costliest(0u) == (u32)NO_EXTRA && costliest(1u) == (u32)NO_EXTRA);
        hold(0u, 1u, 60u, PACK);                            // extra 0 sounds
        extras[0].cost_last = 100000u;
        extras[1].sound = 9u;                               // extra 1 only rings
        extras[1].ring_left = 10u;
        extras[1].cost_last = 50000u;
        u32 cut_pick = costliest(0u), ring_pick = costliest(1u);
        CHECK(cut_pick == 0u && ring_pick == 1u);
        empty_extra(0u);
        extras[0].sound = NO_SOUND;
        empty_extra(1u);
        extras[1].sound = NO_SOUND;

        // The note offs that come for a kept extra: dropped without a swap, nothing told, no note function called, its
        // fade-in not spent; a held note they end is ended. With a note on among them they stay for take_notes; on an
        // extra that sounds or rings they stay too.
        held_on(x, 62u, PACK);                              // a held note whose voice has ended (a drum's hit)
        wait_raw(I, PACK, 60u, 0u);                         // a note off of a note the guard let go
        wait_raw(I, PACK, 61u, 100u);
        x->wait[(x->wait_head - 1u) & (WAIT - 1)] |= SKIP;  // a note on taken back
        wait_raw(I, PACK, 62u, 0u);
        lost_before = lost_head[PACK];
        refused_before = refused;
        mock_ons = mock_offs = 0;
        u32 dropped = drop_offs(x);
        CHECK(dropped == 1u && waiting(x) == 0 && x->held_count == 0 && x->fade_in == 1u);
        CHECK(lost_head[PACK] == lost_before && refused == refused_before && mock_ons == 0 && mock_offs == 0);
        wait_raw(I, PACK, 60u, 0u);
        wait_on(I, PACK, 64u);
        u32 with_on = drop_offs(x);
        CHECK(with_on == 0 && waiting(x) == 2u);
        x->wait_tail = x->wait_head;
        wait_raw(I, PACK, 60u, 0u);
        x->ring_left = 3u;                                  // it rings: its note off goes through the swap as before
        CHECK(drop_offs(x) == 0 && waiting(x) == 1u);
        x->ring_left = 0;
        x->sounding = 1u;
        CHECK(drop_offs(x) == 0 && waiting(x) == 1u);
        x->sounding = 0;
        x->fade = FADE_RING;
        CHECK(drop_offs(x) == 0 && waiting(x) == 1u);
        x->fade = FADE_NONE;
        x->wait_tail = x->wait_head;

        for (u32 l = 0; l < (u32)OP1F_EXTRA_LINES; ++l) {
            lines[l].state = LINE_NONE;
            lines[l].at = 0;
            lines[l].handle = 0;
        }
        for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i) extras[i].string_handle = 0;
        fresh();
        printf("a fade's end: a cut by the guard keeps type %u on sound %u, %u store words cleared, %u wrong, room %u, "
               "line %u then %u; an install's cut -> sound %u; a ring ended keeps type %u; a kept extra at 400000 -> cut "
               "%u, ring %u; its note offs alone -> dropped %u, with a note on -> %u\n", delay.type, SOUND, cleared,
               wrong, room, (u32)LINE_WIPE, after_frame, install_sound, ring_type, cut_pick, ring_pick, dropped, with_on);
    }

    // 13. A sound that goes first (base 66, op1f_extra_first). A pack marks one sound; when the guard would refuse a
    // note on of it for room, the oldest tails of the other extras (voices that sound with their key up and may be
    // ended: a synth's every one, a drum sampler's in a one-shot or group mode whose fade is short) are marked to end,
    // oldest first across extras, only as many as the note's shortfall less its credit needs, each extra counted once in
    // the note's wait; never the extra's own, a fading one's, a sound's that goes first, one not learned (voice_part), nor
    // one marked for another note. A marked tail begins its end before its extra's render (a synth voice the steal's fall,
    // a drum voice the choke) and is followed after it until silent; its room goes to the waiter's tail_fresh, moved into
    // its credit at the next block's start (guard_block), the credit held under the load's excess over the last block. The
    // note waits on its list (2) while its tails end and in the block they went silent, then is taken on the credit (1),
    // the credit kept; refused as before (0) when all the tails there are cannot free the shortfall, or after
    // TAIL_WAIT_MOST busy blocks. A wait ends when its note is taken, refused or taken back; a victim emptied gives its
    // room at once. The tails' stand-ins: the synth's six voice records (mock_records), the list's entries (mock_list,
    // word 4 the voice), the active bytes (mock_active, mock_drum_active), the drum's objects (drum_objects), keys, key
    // records and release steps; the render is the test setting them. guard_block reads the block's time at BLOCK_TOOK:
    // the harness maps that page (map_block_took).
    {
        static Op1fCard lead = card("lead");
        static u32 drum_objects[8][16];                     // a drum voice's engine object: +0 its table, +0x1c its level,
                                                            // +0x2c its key's state, +0x35 a byte: fading
        const int mapped = map_block_took();
        CHECK(mapped);
        // The marks: one sound a pack, first_any following them; -1 (any number outside 0 to 15) clears.
        CHECK(first_any == 0 && op1f_extra_first(&lead, 3) == 0 && first_any == 0);   // not joined: nothing noted
        CHECK(op1f_extra_first(0, 3) == 0 && first_any == 0);
        CHECK(op1f_extra_join(&lead) == 1);
        const u32 L = pack_of(&lead);
        CHECK(L == 2u && op1f_extra_first(&lead, 3) == 1 && first_of[L] == 4u && first_any != 0);
        CHECK(is_first(3u) == 1u && is_first(2u) == 0);
        const u32 marked = first_any != 0 ? 1u : 0u;
        CHECK(op1f_extra_first(&a, 9) == 1 && is_first(9u) == 1u && is_first(3u) == 1u);   // two packs, a sound each
        CHECK(op1f_extra_first(&a, 5) == 1 && is_first(9u) == 0 && is_first(5u) == 1u);    // a later call replaces it
        CHECK(op1f_extra_first(&a, -1) == 1 && first_of[A] == 0 && is_first(5u) == 0 && first_any != 0);
        CHECK(op1f_extra_first(&lead, 16) == 1 && first_of[L] == 0 && is_first(3u) == 0);
        const u32 cleared = first_any;
        CHECK(cleared == 0);
        CHECK(op1f_extra_first(&lead, 3) == 1 && first_any != 0);

        auto mocks_clear = [&]() {
            memset(mock_records, 0, sizeof mock_records);
            memset(mock_list, 0, sizeof mock_list);
            memset(mock_active, 0, sizeof mock_active);
            memset(mock_drum_active, 0, sizeof mock_drum_active);
            memset(mock_drum_objects, 0, sizeof mock_drum_objects);
            memset(mock_drum_keys, 0, sizeof mock_drum_keys);
            memset(mock_key_records, 0, sizeof mock_key_records);
            memset(mock_releases, 0, sizeof mock_releases);
            memset(drum_objects, 0, sizeof drum_objects);
            mock_list_count = 0;
        };
        // A new block: the guard's step at its start, the last block having taken `took` cycles.
        auto next_block = [&](u32 took) {
            if (!mapped) return;
            RD32(BLOCK_TOOK) = took;
            over_blocks = 0;
            guard_block();
        };
        // Synth voices that sound in their release (state 4), for a render to come, and voice 5 held by a note of the
        // victim's own (state 2): the victim sounds on after its tails end, so that their room is given (tails_follow).
        auto synth_tails = [&](u32 voices) {
            for (u32 v = 0; v < 6u; ++v)
                if ((voices & (1u << v)) != 0) {
                    mock_active[v] = 1u;
                    mock_records[5u * v] = 4u;
                }
            mock_active[5] = 1u;
            mock_records[25] = 2u;
        };

        // tails_after (a synth extra after its render, its state in): the active voices less those the list's notes
        // hold; a voice newly a tail gets the next stamp; a one-voice mode's entry (-2) holds them all.
        fresh();
        mocks_clear();
        Extra* t = &extras[1];
        t->sound = 1u;
        mock_active[0] = mock_active[1] = mock_active[2] = mock_active[4] = 1u;
        mock_list_count = 2u;
        mock_list[0 * 5 + 4] = 1u;                          // a held note on voice 1
        mock_list[1 * 5 + 4] = (u32)-1;                     // a note whose voice a later note took
        tails_after(t, SYNTH, 1u);
        const u32 seen = t->tails;
        CHECK(seen == 0x15u && held_voices() == 0x2u);
        CHECK(t->tail_stamp[0] < t->tail_stamp[2] && t->tail_stamp[2] < t->tail_stamp[4]);
        const u32 s0 = t->tail_stamp[0], s4 = t->tail_stamp[4];
        mock_active[5] = 1u;                                // voice 5's key up after theirs
        tails_after(t, SYNTH, 1u);
        CHECK(t->tails == 0x35u && t->tail_stamp[0] == s0 && t->tail_stamp[4] == s4 && t->tail_stamp[5] > s4);
        const u32 newer = t->tail_stamp[5] > s4 ? 1u : 0u;
        mock_list[1 * 5 + 4] = (u32)-2;                     // a one-voice play mode: its held note holds every voice
        tails_after(t, SYNTH, 1u);
        CHECK(t->tails == 0 && held_voices() == 0x3fu);
        mock_list[1 * 5 + 4] = (u32)-1;                     // voices 4 and 5 the unit's own to end (state 8, 7): no tails
        mock_records[20] = 8u;
        mock_records[25] = 7u;
        tails_after(t, SYNTH, 1u);
        const u32 own_left = t->tails;
        CHECK(own_left == 0x5u && mock_active[4] == 1u && mock_active[5] == 1u);

        // A drum sampler's tails (type 9) on drum slot 2: a voice that sounds with its key up (+0x2c 2), not fading
        // (+0x35 0), its key in a one-shot or group mode (1, 2) and its fade short (a release step of 0x10000 a sample:
        // 0x800000 a block, its level 0x1000000 gone in two); not a key in mode 0, a key held (+0x2c 1), a dbox object
        // (another table), a key past 23, a hit not yet rendered (+0x34 not 0), nor any of them under a long fade (a step
        // of 0x100). Marked, it is choked (+0x35 1, +0x2c 2) and gives its room when its active byte is 0 while the extra
        // sounds on (voices 1 to 5 here); one a key of its own took (+0x2c 1) or hit again (+0x35 0) is dropped.
        const u32 SLOT = 2u;
        auto drum_voice = [&](u32 v, u32 key, u32 mode, u32 table, u32 state) {
            mock_drum_active[v] = 1u;
            drum_objects[v][0] = table;
            drum_objects[v][7] = 0x1000000u;                // +0x1c its level
            drum_objects[v][11] = state;                    // +0x2c
            mock_drum_objects[v] = (u32)(size_t)drum_objects[v];
            mock_drum_keys[v] = key;
            if (key < 24u) mock_key_records[192u * SLOT + 8u * key + 3u] = mode << 29;   // its key record's +0xc
        };
        auto fading_byte = [&](u32 v) { return (u32)((const unsigned char*)drum_objects[v])[0x35]; };
        fresh();
        mocks_clear();
        mock_releases[8] = 0x10000u;                        // index 8: no fade-out set on the keys
        drum_voice(0u, 0u, 1u, DRUM_SAMPLER_TABLE, 2u);     // one-shot, key up: a tail
        drum_voice(1u, 1u, 0u, DRUM_SAMPLER_TABLE, 2u);     // mode 0: it fades from its key up
        drum_voice(2u, 2u, 1u, DRUM_SAMPLER_TABLE, 1u);     // its key held
        drum_voice(3u, 3u, 1u, 0x12345678u, 2u);            // dbox's object
        drum_voice(4u, 24u, 1u, DRUM_SAMPLER_TABLE, 2u);    // no key record of its own
        drum_voice(5u, 6u, 1u, DRUM_SAMPLER_TABLE, 2u);     // a hit not yet rendered
        ((unsigned char*)drum_objects[5])[0x34] = 1u;
        drum_voice(6u, 7u, 1u, DRUM_SAMPLER_TABLE, 2u);     // one-shot, key up: a tail
        drum_voice(7u, 5u, 2u, DRUM_SAMPLER_TABLE, 2u);     // group mode, key up: a tail
        Extra* f = &extras[0];
        Extra* d = &extras[3];
        f->sound = 3u;
        d->sound = 8u + SLOT;
        tails_after(d, DRUM, SLOT);
        const u32 drum_seen = d->tails;
        CHECK(drum_seen == 0xc1u);
        mock_releases[8] = 0x100u;                          // a long fade: no tail
        tails_after(d, DRUM, SLOT);
        CHECK(d->tails == 0);
        mock_releases[8] = 0x10000u;
        tails_after(d, DRUM, SLOT);
        CHECK(d->tails == 0xc1u && d->tail_stamp[0] < d->tail_stamp[6] && d->tail_stamp[6] < d->tail_stamp[7]);
        CHECK(goes_first(0u, 100000u, 0u) == 0 && d->end_mask == 0);   // what a voice of it costs not learned: none given
        d->cost_one = 20000u;
        d->cost_many = 60000u;
        d->many_voices = 2u;                                // 40,000 a voice
        busy_blocks = 50u;
        CHECK(goes_first(0u, 100000u, 0u) == 2u && d->end_mask == 0xc1u && d->end_for == 1u && d->end_each == 40000u);
        CHECK(f->tail_wait == 1u && f->tail_credit == 0 && f->tail_fresh == 0 && f->tail_since == 50u);
        u32 tails_before = guard_tails;
        tails_begin(d, DRUM, SLOT);
        const u32 choked = d->falling;
        CHECK(choked == 0xc1u && d->end_mask == 0 && guard_tails == tails_before + 3u && f->tail_fresh == 0);
        CHECK(fading_byte(0) == 1u && drum_objects[0][11] == 2u && fading_byte(7) == 1u && drum_objects[7][11] == 2u);
        CHECK(fading_byte(1) == 0 && fading_byte(2) == 0 && fading_byte(5) == 0 && drum_objects[2][11] == 1u);
        tails_after(d, DRUM, SLOT);                         // choked: fading, no tails any more
        CHECK(d->tails == 0);
        mock_drum_active[0] = 0;                            // the render: voice 0 over; voice 6 taken by a key of its own,
        drum_objects[6][11] = 1u;                           // voice 7 hit again
        ((unsigned char*)drum_objects[7])[0x35] = 0;
        tails_follow(d, DRUM);
        const u32 drum_fresh = f->tail_fresh;
        CHECK(drum_fresh == 40000u && d->falling == 0 && d->end_for == 0 && f->tail_wait == 0);

        // end_oldest_tails and goes_first. Extra 0 on sound 3 (it goes first); extras 1 and 2 on synth sounds 1 and 2
        // hold tails of known stamps, what one more voice costs each learned (voice_part: 20,009 and 30,000); extra 3, a
        // drum sound's, when `third`, holds the oldest tail of all (40,000 a voice); extra 0's own tail is never its own.
        auto scene = [&](u32 third) {
            fresh();
            mocks_clear();
            busy_blocks = 100u;
            load = 480000u;
            ring_cost = 0;
            room_taken = 0;
            const u32 sounds[4] = { 3u, 1u, 2u, 10u };
            for (u32 i = 0; i < 4u; ++i) {
                extras[i].sound = sounds[i];
                extras[i].sounding = 1u;
            }
            Extra* e = extras;
            e[0].cost_one = 20000u; e[0].cost_many = 60000u; e[0].many_voices = 2u;
            e[1].cost_one = 40000u; e[1].cost_many = 100000u; e[1].many_voices = 4u;
            e[2].cost_one = 30000u; e[2].cost_many = 60000u; e[2].many_voices = 2u;
            e[3].cost_one = 20000u; e[3].cost_many = 60000u; e[3].many_voices = 2u;
            e[0].tails = 0x1u; e[0].tail_stamp[0] = 2u;
            e[1].tails = 0x7u; e[1].tail_stamp[0] = 10u; e[1].tail_stamp[1] = 13u; e[1].tail_stamp[2] = 16u;
            e[2].tails = 0x9u; e[2].tail_stamp[0] = 11u; e[2].tail_stamp[3] = 12u;
            e[3].tails = third ? 0x2u : 0u; e[3].tail_stamp[1] = 1u;
        };
        scene(0u);
        CHECK(voice_room(&extras[1]) == 20009u && voice_room(&extras[2]) == 30000u && voice_room(&extras[3]) == 40000u);
        u32 go = goes_first(0u, 60000u, 0u);                    // 20,009 + 30,000 + 30,000: three tails, two extras
        CHECK(go == 2u && extras[1].end_mask == 0x1u && extras[2].end_mask == 0x9u && f->end_mask == 0);
        CHECK(extras[1].end_for == 1u && extras[2].end_for == 1u && extras[1].end_each == 20009u &&
              extras[2].end_each == 30000u);
        CHECK(f->tail_wait == 2u && f->tail_credit == 0 && f->tail_since == 100u);
        const u32 mask_one = extras[1].end_mask, mask_two = extras[2].end_mask, wait_two = f->tail_wait,
                  credit_marked = f->tail_credit;
        // The answers: 2 while its tails end and in the block the last went silent, 1 in the next block, its credit
        // kept. Extra 2's voice 3 is still falling (state 6) after its first render: followed, freed at the next.
        u32 answers[5];
        answers[0] = goes_first(0u, 60000u, 0u);                // the same block again: nothing more marked
        CHECK(extras[1].end_mask == 0x1u && extras[2].end_mask == 0x9u && f->tail_wait == 2u);
        next_block(300000u);                                // block 101: the load 450,000, its excess 150,000
        CHECK(busy_blocks == 101u && load == 450000u);
        synth_tails(0x1u);
        tails_begin(&extras[1], SYNTH, 1u);
        CHECK(extras[1].falling == 0x1u && mock_records[0] == (u32)ENVELOPE_STEAL);
        mock_records[0] = (u32)ENVELOPE_PENDING;            // the render: its fall over
        tails_follow(&extras[1], SYNTH);
        CHECK(f->tail_fresh == 20009u && f->tail_wait == 1u && extras[1].end_for == 0 && mock_active[0] == 0);
        answers[1] = goes_first(0u, 60000u, 0u);
        synth_tails(0x9u);
        tails_begin(&extras[2], SYNTH, 2u);
        mock_records[0] = (u32)ENVELOPE_PENDING;            // voice 0's fall over, voice 3's not yet
        tails_follow(&extras[2], SYNTH);
        const u32 still_falling = extras[2].falling;
        CHECK(still_falling == 0x8u && mock_records[15] == (u32)ENVELOPE_STEAL && mock_active[3] == 1u);
        CHECK(f->tail_fresh == 50009u && f->tail_wait == 1u && extras[2].end_for == 1u);
        answers[2] = goes_first(0u, 60000u, 0u);
        next_block(300000u);                                // block 102: the fresh room moved into the credit
        CHECK(f->tail_credit == 50009u && f->tail_fresh == 0);
        mock_records[15] = (u32)ENVELOPE_PENDING;           // extra 2's render: voice 3's fall over
        tails_follow(&extras[2], SYNTH);
        CHECK(extras[2].falling == 0 && f->tail_fresh == 30000u && f->tail_wait == 0 && extras[2].end_for == 0);
        answers[3] = goes_first(0u, 60000u, 0u);                // 50,009 of 60,000, the rest silent in this block only
        next_block(300000u);                                // block 103: 50,009 less a sixteenth, 46,884, under the excess (95,508), and 30,000: 76,884
        answers[4] = goes_first(0u, 60000u, 0u);
        const u32 credit_then = f->tail_credit;
        CHECK(answers[0] == 2u && answers[1] == 2u && answers[2] == 2u && answers[3] == 2u && answers[4] == 1u);
        CHECK(credit_then == 76884u && f->tail_wait == 0 && f->tail_since == 0);
        CHECK(extras[1].tails == 0x6u && extras[2].tails == 0 && extras[1].end_mask == 0 && extras[2].end_mask == 0);

        // The guard's step (b): the credit held under the load's excess over the last block's cost, then the room
        // gone silent in the last block added.
        f->tail_credit = 80000u;
        f->tail_fresh = 20000u;
        load = 480000u;
        next_block(400000u);                                // the load 450,000 over a block of 400,000: 50,000
        const u32 capped_credit = f->tail_credit;
        CHECK(load == 450000u && capped_credit == 70000u && f->tail_fresh == 0);
        f->tail_credit = 30000u;
        load = 480000u;
        next_block(400000u);
        CHECK(f->tail_credit == 28125u);                    // under the excess: a sixteenth less, as the load
        next_block(480000u);                                // the load the last block's own cost: nothing held
        CHECK(load == 480000u && f->tail_credit == 0);

        // A drum extra's tail older than all: marked first ...
        scene(1u);
        CHECK(goes_first(0u, 60000u, 0u) == 2u && extras[3].end_mask == 0x2u && extras[1].end_mask == 0x1u &&
              extras[2].end_mask == 0 && f->tail_wait == 2u);
        const u32 mask_third = extras[3].end_mask;
        // ... but none from an extra whose sound goes first, a fading one, one not learned, or one marked for another.
        u32 none = 0;
        for (u32 why = 0; why < 4u; ++why) {
            scene(1u);
            Extra* y = &extras[3];
            if (why == 0) {
                CHECK(op1f_extra_first(&a, 10) == 1);
            } else if (why == 1) {
                y->fade = FADE_RING;
            } else if (why == 2) {
                y->cost_one = 0;
            } else {
                y->tails = 0x3u;                            // an old tail free, one marked for extra 1's note
                y->tail_stamp[0] = 3u;
                y->end_mask = 0x2u;
                y->end_for = 2u;
            }
            u32 g = goes_first(0u, 60000u, 0u);
            u32 kept = why == 3u ? (y->end_mask == 0x2u && y->end_for == 2u) : (y->end_mask == 0 && y->end_for == 0);
            if (g == 2u && kept && extras[1].end_mask == 0x1u && extras[2].end_mask == 0x9u && f->tail_wait == 2u) ++none;
            if (why == 0) CHECK(op1f_extra_first(&a, -1) == 1);
        }
        CHECK(none == 4u);
        // All the tails there are: 120,027 marks every one; 120,028 marks nothing and answers 0.
        scene(0u);
        u32 all_tails = goes_first(0u, 120027u, 0u);
        CHECK(all_tails == 2u && extras[1].end_mask == 0x7u && extras[2].end_mask == 0x9u && f->tail_wait == 2u);
        scene(0u);
        u32 too_short = goes_first(0u, 120028u, 0u);
        CHECK(too_short == 0 && extras[1].end_mask == 0 && extras[2].end_mask == 0 && extras[1].end_for == 0 &&
              extras[2].end_for == 0 && f->tail_wait == 0 && f->tail_since == 0);
        // A sound not marked first: 0, nothing marked; its mark cleared during a wait: 0, the wait over.
        scene(0u);
        f->sound = 4u;
        CHECK(goes_first(0u, 60000u, 0u) == 0 && extras[1].end_mask == 0 && extras[2].end_mask == 0 && f->tail_wait == 0);
        f->sound = 3u;
        CHECK(goes_first(0u, 60000u, 0u) == 2u && f->tail_since == 100u);
        CHECK(op1f_extra_first(&lead, -1) == 1 && first_any == 0);
        CHECK(goes_first(0u, 60000u, 0u) == 0 && f->tail_since == 0 && f->tail_wait == 0 && extras[1].end_mask == 0 &&
              extras[2].end_mask == 0 && extras[1].end_for == 0);
        CHECK(op1f_extra_first(&lead, 3) == 1);
        // TAIL_WAIT_MOST busy blocks and its tails not silent: 0, every mark for it cleared, another's mark kept.
        CHECK(TAIL_WAIT_MOST == 4);
        scene(0u);
        extras[3].end_mask = 0x1u;                          // marked for extra 2's note
        extras[3].end_for = 3u;
        u32 waited[5];
        for (u32 k = 0; k < 5u; ++k) {
            busy_blocks = 200u + k;
            waited[k] = goes_first(0u, 60000u, 0u);
        }
        CHECK(waited[0] == 2u && waited[1] == 2u && waited[2] == 2u && waited[3] == 2u && waited[4] == 0);
        CHECK(extras[1].end_mask == 0 && extras[1].end_for == 0 && extras[2].end_mask == 0 && extras[2].end_for == 0);
        CHECK(extras[3].end_mask == 0x1u && extras[3].end_for == 3u);
        CHECK(f->tail_wait == 0 && f->tail_since == 0);

        // take_notes on extra 0 over the budget (a load of 480,000 and a room of 60,000: 40,000 short), the reviewer's
        // chord (a): the note on and the one after it wait (2), wait_tail on it, nothing refused or told; still in the
        // block its tails went silent; in the next it is taken on its credit (1), the credit kept, and the next note
        // (100,000 short) marks only what the credit lacks (49,991): two tails more, where without the credit no tails
        // there are would do.
        scene(0u);
        f->cost_one = f->cost_many = f->many_voices = 0;    // its room the plain rule's
        busy_blocks = 300u;
        mock_ons = mock_offs = 0;
        wait_raw(0u, A, 50u, 0u);                           // a note off ahead of it
        wait_on(0u, A, 60u);
        wait_on(0u, A, 64u);
        u32 refused_before = refused, guard_before = guard_refused, lost_before = lost_head[A];
        take_notes(f, 3u, SYNTH, 3u, 60000u, 0u);
        const u32 waits = waiting(f);
        CHECK(waits == 2u && f->wait_tail == 1u && mock_offs == 1u && mock_ons == 0 && room_taken == 0);
        CHECK(refused == refused_before && guard_refused == guard_before && lost_head[A] == lost_before);
        CHECK(f->tail_wait == 2u && f->tail_credit == 0 && f->tail_since == 300u && f->room_last == 60000u);
        CHECK(extras[1].end_mask == 0x1u && extras[2].end_mask == 0x1u);
        next_block(480000u);                                // block 301: the tails' extras render, their tails silent
        for (u32 j = 1; j <= 2u; ++j) {
            synth_tails(0x1u);
            tails_begin(&extras[j], SYNTH, j);
            mock_records[0] = (u32)ENVELOPE_PENDING;
            tails_follow(&extras[j], SYNTH);
        }
        CHECK(f->tail_fresh == 50009u && f->tail_wait == 0);
        take_notes(f, 3u, SYNTH, 3u, 60000u, 0u);
        CHECK(waiting(f) == 2u && f->wait_tail == 1u && mock_ons == 0 && room_taken == 0);
        next_block(480000u);                                // block 302: the credit 50,009
        CHECK(load == 480000u && f->tail_credit == 50009u);
        u32 note_room = room_of(f, 90000u, 0u);
        take_notes(f, 3u, SYNTH, 3u, note_room, 0u);
        const u32 taken = mock_ons, credit_kept = f->tail_credit;
        CHECK(note_room == 60000u && taken == 1u && room_taken == 60000u && f->held_count == 1u && credit_kept == 50009u);
        const u32 chord_one = extras[1].end_mask, chord_two = extras[2].end_mask;
        CHECK(chord_one == 0x2u && chord_two == 0x8u && f->tail_wait == 2u && f->tail_since == 302u);
        CHECK(waiting(f) == 1u && f->wait_tail == 2u && refused == refused_before && lost_head[A] == lost_before);
        // A stale wait ended by take_notes (d): its waiting note taken back (SKIP) ...
        f->wait[2u & (WAIT - 1)] |= SKIP;
        next_block(480000u);
        take_notes(f, 3u, SYNTH, 3u, 60000u, 0u);
        const u32 back_wait = f->tail_wait;
        CHECK(back_wait == 0 && f->tail_since == 0 && waiting(f) == 0 && extras[1].end_mask == 0 &&
              extras[1].end_for == 0 && extras[2].end_mask == 0 && extras[2].end_for == 0 && refused == refused_before);
        // ... or let in plainly: the load fell before its tails ended.
        wait_on(0u, A, 67u);
        take_notes(f, 3u, SYNTH, 3u, 60000u, 0u);
        CHECK(waiting(f) == 1u && f->tail_wait == 2u && f->tail_since != 0 && mock_ons == 1u);
        room_taken = 0;
        load = 400000u;
        take_notes(f, 3u, SYNTH, 3u, 60000u, 0u);
        const u32 plain_wait = f->tail_wait;
        CHECK(mock_ons == 2u && waiting(f) == 0 && plain_wait == 0 && f->tail_since == 0 && extras[1].end_mask == 0 &&
              extras[2].end_mask == 0 && refused == refused_before);

        // build_takes (e): a build's first note that does not fit, of a sound that goes first, waits for tails (2):
        // nothing built, refused or told, its notes kept; once they are silent, the next block's credit builds it.
        scene(0u);
        busy_blocks = 500u;
        load = 400000u;
        wait_on(0u, A, 60u);
        wait_raw(0u, A, 60u, 0u);
        refused_before = refused;
        lost_before = lost_head[A];
        u32 build_first = build_takes(f, 3u, 186000u);      // 86,000 short: four tails, two extras
        CHECK(build_first == 0 && waiting(f) == 2u && f->wait_tail == 0 && refused == refused_before &&
              lost_head[A] == lost_before && f->tail_wait == 2u && f->tail_since == 500u);
        CHECK(extras[1].end_mask == 0x3u && extras[2].end_mask == 0x9u);
        const u32 ending[3] = { 0, 0x3u, 0x9u };
        for (u32 j = 1; j <= 2u; ++j) {
            synth_tails(ending[j]);
            tails_begin(&extras[j], SYNTH, j);
            for (u32 v = 0; v < 6u; ++v)
                if ((ending[j] & (1u << v)) != 0) mock_records[5u * v] = (u32)ENVELOPE_PENDING;
            tails_follow(&extras[j], SYNTH);
        }
        CHECK(f->tail_fresh == 100018u && f->tail_wait == 0);
        CHECK(build_takes(f, 3u, 186000u) == 0 && waiting(f) == 2u);   // silent in this block only: it still waits
        next_block(400000u);
        load = 400000u;
        u32 build_then = build_takes(f, 3u, 186000u);
        CHECK(build_then == 1u && waiting(f) == 2u && f->tail_since == 0 && refused == refused_before);
        f->wait_tail = f->wait_head;

        // A wait whose note leaves the list outside take_notes is over: a build's first note taken back and dropped by
        // build_takes, or a built idle extra's waiting note taken back and dropped by drop_offs: the wait over, the
        // victims' marks gone, end_for 0, nothing refused. A note at another place after a wait whose note was taken
        // back between two runs is a new wait (2, tails marked again), where the old wait's timeout (ten busy blocks
        // later) would refuse it; the same note after those blocks is still refused by its timeout.
        auto wait_gone = [&]() {
            return f->tail_since == 0 && f->tail_wait == 0 && extras[1].end_mask == 0 && extras[2].end_mask == 0 &&
                   extras[1].end_for == 0 && extras[2].end_for == 0 ? 1u : 0u;
        };
        scene(0u);
        busy_blocks = 800u;
        load = 400000u;
        wait_on(0u, A, 60u);
        refused_before = refused;
        CHECK(build_takes(f, 3u, 186000u) == 0 && f->tail_since == 800u && f->tail_at == 0 && f->tail_wait == 2u);
        CHECK(extras[1].end_mask == 0x3u && extras[2].end_mask == 0x9u && extras[1].end_for == 1u);
        f->wait[0] |= SKIP;                                 // taken back (op1f_extra_stop)
        CHECK(build_takes(f, 3u, 186000u) == 0 && waiting(f) == 0);
        const u32 build_over = wait_gone();
        CHECK(build_over == 1u && refused == refused_before);
        scene(0u);
        busy_blocks = 810u;
        f->type = 3u;                                       // built and idle: not sounding, not ringing
        f->sounding = 0;
        wait_on(0u, A, 60u);
        take_notes(f, 3u, SYNTH, 3u, 60000u, 0u);           // 40,000 short: it waits
        CHECK(waiting(f) == 1u && f->tail_since == 810u && f->tail_at == 0 && f->tail_wait == 2u && extras[1].end_for == 1u);
        f->wait[0] |= SKIP;
        CHECK(drop_offs(f) == 1u && waiting(f) == 0);
        const u32 idle_over = wait_gone();
        CHECK(idle_over == 1u && refused == refused_before);
        scene(0u);                                          // the note at place 0 waits from block 820 ...
        busy_blocks = 820u;
        mock_ons = 0;
        wait_on(0u, A, 60u);
        take_notes(f, 3u, SYNTH, 3u, 60000u, 0u);
        CHECK(waiting(f) == 1u && f->tail_since == 820u && f->tail_at == 0);
        f->wait[0] |= SKIP;                                 // ... is taken back, and a new note comes at place 1
        wait_on(0u, A, 62u);
        busy_blocks = 830u;
        take_notes(f, 3u, SYNTH, 3u, 60000u, 0u);
        const u32 other_place = waiting(f) == 1u && f->wait_tail == 1u ? 2u : 0u;
        CHECK(other_place == 2u && f->tail_since == 830u && f->tail_at == 1u && f->tail_wait == 2u && mock_ons == 0);
        CHECK(extras[1].end_mask == 0x1u && extras[2].end_mask == 0x1u && refused == refused_before);
        scene(0u);                                          // the same note, ten blocks on: its timeout
        busy_blocks = 820u;
        wait_on(0u, A, 60u);
        take_notes(f, 3u, SYNTH, 3u, 60000u, 0u);
        busy_blocks = 830u;
        u32 same_note = goes_first(0u, 40000u, 0u);
        CHECK(same_note == 0 && wait_gone() == 1u);
        f->wait_tail = f->wait_head;

        // A victim emptied while marked (c), and one quieted while its tail falls: no room (what they cost goes with
        // the extra's own), the waiter told each time, its wait 0 at the last. The waiter's own side stays through
        // quiet_extra and empty_extra; keep_extra and drop_extra (throw_wait: its notes thrown) end its wait and drop
        // its credit and its fresh room.
        scene(0u);
        CHECK(goes_first(0u, 60000u, 0u) == 2u && f->tail_wait == 2u);
        synth_tails(0x1u);
        tails_begin(&extras[1], SYNTH, 1u);
        CHECK(extras[1].falling == 0x1u && f->tail_wait == 2u);
        empty_extra(2u);
        CHECK(f->tail_fresh == 0 && f->tail_wait == 1u && extras[2].end_mask == 0 && extras[2].falling == 0 &&
              extras[2].end_for == 0 && extras[2].tails == 0);
        quiet_extra(1u);
        const u32 emptied_fresh = f->tail_fresh, emptied_wait = f->tail_wait;
        CHECK(emptied_fresh == 0 && emptied_wait == 0 && extras[1].falling == 0 && extras[1].end_for == 0 &&
              extras[1].tails == 0);
        auto waiter = [&]() {
            f->tail_credit = 5000u;
            f->tail_fresh = 7000u;
            f->tail_wait = 1u;
            f->tail_since = 600u;
        };
        auto waiter_gone = [&]() {
            return f->tail_credit == 0 && f->tail_fresh == 0 && f->tail_wait == 0 && f->tail_since == 0;
        };
        waiter();
        quiet_extra(0u);
        empty_extra(0u);
        CHECK(f->tail_credit == 5000u && f->tail_fresh == 7000u && f->tail_wait == 1u && f->tail_since == 600u);
        keep_extra(0u, WHY_BUDGET);
        CHECK(waiter_gone());
        waiter();
        drop_extra(0u, WHY_BUDGET);
        CHECK(waiter_gone() && f->sound == (u32)NO_SOUND);

        // tails_begin and tails_follow on extra 1, its tails marked for extra 0's note (20,000 each). Voices 0, 3 and 4
        // begin the fall (state 6, age 0); voice 1, held by a note of the list now, is given up; voice 2, whose active
        // byte is 0, is given up too, no room (its last render is not in this block's cost). The render ends voice 0's
        // fall (state 7: freed; the extra sounds on, voice 1 held: its room), leaves voice 3 falling (6) and voice 4
        // taken by a note of its own (2: dropped, no room); the next render ends voice 3's (its room, voices 1 and 4 on).
        fresh();
        mocks_clear();
        busy_blocks = 700u;
        Extra* y = &extras[1];
        y->sound = 1u;
        f->sound = 3u;
        f->tail_wait = 1u;
        f->tail_since = 699u;
        y->tails = 0x1fu;
        y->end_mask = 0x1fu;
        y->end_for = 1u;
        y->end_each = 20000u;
        mock_active[0] = mock_active[1] = mock_active[3] = mock_active[4] = 1u;
        for (u32 v = 0; v < 6u; ++v) {
            mock_records[5u * v] = 4u;                      // its release
            mock_records[5u * v + 1u] = 5000u + v;          // its age
            mock_records[5u * v + 2u] = 100u + v;           // its level
        }
        mock_list_count = 1u;
        mock_list[4] = 1u;                                  // voice 1 held by a note now
        tails_before = guard_tails;
        tails_begin(y, SYNTH, 1u);
        const u32 begun = y->falling;
        CHECK(begun == 0x19u && y->end_mask == 0 && guard_tails == tails_before + 3u && y->tails == 0x1bu);
        CHECK(f->tail_fresh == 0 && f->tail_wait == 1u && y->end_for == 1u);
        CHECK(mock_records[0] == (u32)ENVELOPE_STEAL && mock_records[1] == 0 && mock_records[2] == 100u);
        CHECK(mock_records[15] == (u32)ENVELOPE_STEAL && mock_records[16] == 0 && mock_records[20] == (u32)ENVELOPE_STEAL);
        CHECK(mock_records[5] == 4u && mock_records[6] == 5001u && mock_records[10] == 4u && mock_records[11] == 5002u);
        mock_records[0] = (u32)ENVELOPE_PENDING;            // the render
        mock_records[20] = 2u;
        tails_follow(y, SYNTH);
        const u32 after_one = y->falling;
        CHECK(after_one == 0x8u && mock_active[0] == 0 && mock_records[0] == 0 && mock_records[2] == 0);
        CHECK(mock_active[4] == 1u && mock_records[20] == 2u && f->tail_fresh == 20000u && f->tail_wait == 1u);
        CHECK(y->tails == 0x1au && y->end_for == 1u);
        mock_records[15] = (u32)ENVELOPE_PENDING;           // the next render
        tails_follow(y, SYNTH);
        const u32 follow_fresh = f->tail_fresh;
        CHECK(y->falling == 0 && mock_active[3] == 0 && mock_records[15] == 0 && mock_records[17] == 0);
        CHECK(follow_fresh == 40000u && f->tail_wait == 0 && y->end_for == 0);

        // Voices the unit itself is taking (their state already 6, 7 or 8) are let be: not begun, untouched, no room;
        // all asked of extra 2 given up so, its waiter told.
        mocks_clear();
        Extra* z = &extras[2];
        z->sound = 2u;
        z->tails = 0x7u;
        z->end_mask = 0x7u;
        z->end_for = 1u;
        z->end_each = 30000u;
        f->tail_wait = 1u;
        const u32 fresh_before = f->tail_fresh;
        for (u32 v = 0; v < 3u; ++v) {
            mock_active[v] = 1u;
            mock_records[5u * v] = 6u + v;
            mock_records[5u * v + 1u] = 77u;
        }
        tails_before = guard_tails;
        tails_begin(z, SYNTH, 2u);
        const u32 unit_taking = z->falling;
        CHECK(unit_taking == 0 && z->end_mask == 0 && z->end_for == 0 && f->tail_wait == 0 && f->tail_fresh == fresh_before);
        CHECK(guard_tails == tails_before && mock_records[0] == 6u && mock_records[1] == 77u && mock_records[5] == 7u &&
              mock_records[10] == 8u && mock_records[11] == 77u);

        // A tail freed by its render gives its room only while its extra sounds on or waits after that render (a voice
        // still active, a note on its list, a note waiting); left silent and idle, it gives none (the guard counts it a
        // ring: ring_cost takes its whole cost off the load), its waiter told all the same. Fading out in this block, it
        // gives none either, another voice on or not.
        u32 silent_room[5];
        for (u32 k = 0; k < 5u; ++k) {
            fresh();
            mocks_clear();
            Extra* w = &extras[2];
            w->sound = 2u;
            w->tails = 0x1u;
            w->end_mask = 0x1u;
            w->end_for = 1u;
            w->end_each = 30000u;
            f->sound = 3u;
            f->tail_wait = 1u;
            mock_active[0] = 1u;
            mock_records[0] = 4u;
            if (k == 1 || k == 4) {                         // another voice of its own sounding
                mock_active[4] = 1u;
                mock_records[20] = 2u;
            }
            if (k == 4) w->fade = FADE_CUT;                 // the guard's cut: faded out in this block
            if (k == 2) {                                   // a note on its list (its voice taken by a later note)
                mock_list_count = 1u;
                mock_list[4] = (u32)-1;
            }
            if (k == 3) wait_on(2u, A, 70u);                // a note waiting for it
            tails_begin(w, SYNTH, 2u);
            mock_records[0] = (u32)ENVELOPE_PENDING;        // the render: its fall over
            tails_follow(w, SYNTH);
            silent_room[k] = f->tail_fresh;
            CHECK(f->tail_wait == 0 && w->end_for == 0 && w->falling == 0 && mock_active[0] == 0);
        }
        CHECK(silent_room[0] == 0 && silent_room[1] == 30000u && silent_room[2] == 30000u && silent_room[3] == 30000u &&
              silent_room[4] == 0);

        printf("a sound that goes first: marked %u, cleared %u; tails 0x%x, a newer one stamped higher %u; drum tails "
               "0x%x, choked 0x%x, given %u; 60000 short -> marked 0x%x and 0x%x, wait %u, credit %u; answers %u %u %u "
               "%u %u, credit %u kept; the guard: 80000 and 20000 fresh over a load 450000 of a block 400000 -> %u; a "
               "drum's older tail -> 0x%x; none from %u of 4; all tails 120027 -> %u, 120028 -> %u; after %u blocks %u; "
               "the chord: %u notes wait, %u taken, credit %u kept, the next marks 0x%x and 0x%x; taken back -> wait %u, "
               "let in -> wait %u; a build waits -> %u, then %u; a note gone outside take_notes -> wait over %u (build), "
               "%u (idle); a new note at another place -> %u, the same note ten blocks on -> %u; a victim emptied and "
               "one quieted -> %u fresh, wait %u; begun 0x%x, falling 0x%x, then %u given; the unit's own 6, 7, 8 -> "
               "begun 0x%x; a freed tail's room: its extra left silent %u, a voice on %u, a list entry %u, a note "
               "waiting %u, fading out with a voice on %u; the unit's own 7 and 8 left out of tails -> 0x%x\n",
               marked, cleared, seen, newer, drum_seen, choked, drum_fresh, mask_one, mask_two, wait_two, credit_marked,
               answers[0], answers[1], answers[2], answers[3], answers[4], credit_then, capped_credit, mask_third, none,
               all_tails, too_short, (u32)TAIL_WAIT_MOST, waited[4], waits, taken, credit_kept, chord_one, chord_two,
               back_wait, plain_wait, build_first, build_then, build_over, idle_over, other_place, same_note,
               emptied_fresh, emptied_wait, begun, after_one, follow_fresh, unit_taking, silent_room[0], silent_room[1],
               silent_room[2], silent_room[3], silent_room[4], own_left);

        CHECK(op1f_extra_first(&lead, -1) == 1 && op1f_extra_first(&a, -1) == 1 && op1f_extra_first(&b, -1) == 1);
        CHECK(first_any == 0);
        fresh();
        mocks_clear();
        load = 0;
        ring_cost = 0;
        room_taken = 0;
        busy_blocks = 0;
        over_blocks = 0;
        mock_ons = mock_offs = 0;
    }

    CHECK(masks_open == 0);
    if (failures) {
        printf("extra sounds host test: %d failed\n", failures);
        return 1;
    }
    printf("extra sounds host test: ok (%d lines)\n", log_lines);
    return 0;
}
