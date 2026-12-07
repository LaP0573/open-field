// Host test of the base's extra sounds (module/build_b59_extra.cpp, base 59), the packs' side only: a pack's ring of
// lost records that overflowed, read. The read answers one record OP1F_EXTRA_MISSED and stops the pack as
// op1f_extra_stop stops it, so that the header's "take every note of yours as ended" holds: its held notes marked to be
// ended at their extra's next swap, its queued and waiting note ons taken back, nothing it queued after the read. The
// render runs the firmware's own code and is never called here; the audio side's own functions (lose, held_on,
// take_stops) stand for it. Built for a 32-bit target (the card header holds four-byte addresses), once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/extra_sounds_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_extra_sounds.py runs it. VERBOSE=1 prints the base's lines.
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#define __attribute__(x)                                // Visual Studio's compiler has no weak names: the harness defines them
#endif
#include <cstdarg>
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

#include "../../../module/build_b59_extra.cpp"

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

static u32 wait_entry(u32 i, u32 at) { return extras[i].wait[at & (WAIT - 1)]; }

static void fresh() {
    for (u32 i = 0; i < (u32)OP1F_EXTRAS; ++i) {
        empty_extra(i);
        extras[i].sound = NO_SOUND;
        extras[i].wait_head = extras[i].wait_tail = 0;
    }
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

    // 6. A drum sound that rides a drum engine that sounds (base 63) is no extra: refused as a sound whose pack engine
    // has no set of voices for an extra, before anything of the firmware's is read; dbox as before.
    mock_drum_rides[3] = 1;
    CHECK(drum_refusal(9u, 3u) == (u32)WHY_PACK_ENGINE);
    CHECK(drum_refusal(10u, 3u) == 0u);
    mock_drum_rides[3] = 0;

    CHECK(masks_open == 0);
    if (failures) {
        printf("extra sounds host test: %d failed\n", failures);
        return 1;
    }
    printf("extra sounds host test: ok (%d lines)\n", log_lines);
    return 0;
}
