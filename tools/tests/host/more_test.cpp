// Host test of base 65's more values (module/build_b64_more.cpp): a pick gives the starts and hands the member to the
// values unit; a loaded member's part taken by its name (held to range, a short list, a member that is not a whole
// number at its start), another name's at the starts, either order of the member and the ride; a part of a pack that
// is away written back as it was beside a present one; op1f_more_set held to range, its member handed (again at the
// frame after OP1F_NOT_NOW, not at all with the values unit away); a hand with no move, with an effect's move in its
// own block and an engine's at the next render, each for one block; the heard values and their fall back; every
// answer of the three helpers; a broken tail refused with one line, each rule; the master with an effect alone. The
// unit's own LFO: the choice set, got and counted (BAD_VALUE, one part at a time, dropped by a pick and by a ride of
// another table), its "lfo" in the member and back through a load, a kept part of an away pack writing it back, the
// longest member in the room; the LFO's moves (two sources summed, a source's newer move, a fifth source, cleared
// after one hand, held at both ends, full scale on a span of 65535, after a wave's move); the LFO page's frame called
// first; a drop compared and cleared under the mask (a newer choice kept, by the frame's drop and by a ride's); the
// pack's two helpers, the set refused when the choice does not fit the place's LFO now.
// Built for a 32-bit target (the card header holds four-byte addresses), once, and run once for every case:
// tools/tests/test_more_unit.py, with emscripten and node,
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/more_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. VERBOSE=1 prints the base's lines.
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#define __attribute__(x)
#endif
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "build_r6e_card.h"
#include "build_r5_base.h"

static int lines;
static char last_line[400];
static bool verbose = getenv("VERBOSE") != 0;
extern "C" void op1f_log(int level, const char*, int, const char* format, ...) {
    ++lines;
    va_list a;
    va_start(a, format);
    vsnprintf(last_line, sizeof last_line, format, a);
    va_end(a);
    if (verbose) fprintf(stderr, "[%d] %s\n", level, last_line);
}

// The clock and the masks. The key thread, once, right before the next mask is taken (`key_place` -1: none): a choice
// set as if between a read of the place's word and the mask.
extern "C" int op1f_more_lfo_set(unsigned place, unsigned choice);
static unsigned mock_clock = 1000, masks_open, masks_taken, key_choice;
static int key_place = -1;
static unsigned mock_cycles() { return mock_clock; }
static unsigned mock_mask_off() {
    if (key_place >= 0) {
        unsigned place = (unsigned)key_place;
        key_place = -1;
        op1f_more_lfo_set(place, key_choice);
    }
    ++masks_open;
    ++masks_taken;
    return 0x55u;
}
static void mock_mask_on(unsigned was) { if (was == 0x55u) --masks_open; }

// The values unit's op1f_keeps_more_set: what it was handed last, and what it answers.
static int keeps_calls, keeps_place = -1, keeps_answer;
static bool keeps_null;
static char keeps_text[2100];
static int keeps_set(unsigned place, const char* text) {
    ++keeps_calls;
    keeps_place = (int)place;
    keeps_null = text == 0;
    snprintf(keeps_text, sizeof keeps_text, "%s", text ? text : "");
    return keeps_answer;
}
static int (*mock_keeps_more_set)(unsigned, const char*) = keeps_set;

// Base 65: the LFO page's frame and fit (module/build_b65_lfo_walk.cpp), weak: 0 while it is away; set by a case below.
static void (*mock_lfo_more_frame)() = 0;
static int (*mock_lfo_more_fits_now)(unsigned, unsigned) = 0;

// The cards unit's list and calls: slot 0 the pack, slot 1 a card that is not in order.
Op1fCards2 op1f_cards_2;
static unsigned calling, inside_call;
extern "C" void op1f_cards_lists() {}
extern "C" int op1f_cards_verdict(unsigned slot) { return slot == 0 ? 0 : 1; }
extern "C" unsigned op1f_cards_calling() { return calling; }
extern "C" int op1f_cards_inside(const Op1fCard*) { return (int)inside_call; }

#include "../../../module/build_b64_more.cpp"

static int failures;
#define CHECK(c) do { if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

// ---- the pack's tables

static const Op1fParam TICK_MORE[3] = {{"attack", 0, 100, 10}, {"mode", -5, 5, 0}, {"depth", 1000, 66535, 2000}};
static const Op1fParam CRUSH_MORE[2] = {{"bits", 1, 16, 8}, {"rate", 0, 1000, 500}};
static const Op1fParam SNAP_MORE[1] = {{"snap", 0, 10, 3}};
static const Op1fParam BENT_MORE[2] = {{"bend", 0, 10, 1}, {"tone", 0, 10, 1}};          // "tone" is a knob value's name
static const Op1fParam WIDE_MORE[1] = {{"wide", 0, 70000, 1}};                             // a range over 65535
static const Op1fParam LATE_MORE[1] = {{"late", 0, 10, 11}};                               // a start outside
static const Op1fParam UPPER_MORE[1] = {{"Upper", 0, 10, 1}};                              // a name outside the rule
static const Op1fParam TOCK_MORE[1] = {{"grit", 0, 9, 4}};
static Op1fParam MANY_MORE[65];
static Op1fEngineMore tick, bent, wide, late, many, upper, outside, none, tock;
static Op1fEffectMore crush, layer;
static Op1fEffect plain;
static Op1fDrumVoicesMore thump;
static Op1fKindHead page;
static Op1fAsk asks[16];
static Op1fCard card, stranger, refused;

static void engine(Op1fEngineMore* t, const char* name, const Op1fParam* more, unsigned count) {
    memset(t, 0, sizeof *t);
    t->engine.head.bytes = OP1F_ENGINE_MORE_BYTES;
    strcpy(t->engine.head.name, name);
    t->engine.count = 2;
    strcpy(t->engine.params[0].name, "pitch");
    strcpy(t->engine.params[1].name, "tone");
    t->engine.params[0].high = t->engine.params[1].high = 100;
    t->more.count = count;
    t->more.values = more;
}

static void effect(Op1fEffectMore* t, const char* name, unsigned flags, const Op1fParam* more, unsigned count) {
    memset(t, 0, sizeof *t);
    t->effect.head.bytes = OP1F_EFFECT_MORE_BYTES;
    t->effect.head.flags = flags;
    strcpy(t->effect.head.name, name);
    t->effect.count = 1;
    strcpy(t->effect.params[0].name, "amount");
    t->effect.params[0].high = 100;
    t->more.count = count;
    t->more.values = more;
}

static void setup() {
    engine(&tick, "tick", TICK_MORE, 3);
    engine(&bent, "bent", BENT_MORE, 2);
    engine(&wide, "wide", WIDE_MORE, 1);
    engine(&late, "late", LATE_MORE, 1);
    engine(&upper, "upper", UPPER_MORE, 1);
    for (unsigned i = 0; i < 65; ++i) {
        snprintf(MANY_MORE[i].name, 16, "v%u", i);
        MANY_MORE[i].high = 1;
    }
    engine(&many, "many", MANY_MORE, 65);
    engine(&outside, "outside", (const Op1fParam*)4, 1);                                  // below the pack's first address
    engine(&none, "none", TICK_MORE, 0);
    engine(&tock, "tock", TOCK_MORE, 1);
    effect(&crush, "crush", 0, CRUSH_MORE, 2);
    effect(&layer, "layer", OP1F_EFFECT_LAYER, CRUSH_MORE, 2);
    memset(&plain, 0, sizeof plain);
    plain.head.bytes = 180;
    strcpy(plain.head.name, "plain");
    plain.count = 1;
    memset(&thump, 0, sizeof thump);
    thump.voices.head.bytes = OP1F_DRUM_VOICES_MORE_BYTES;
    thump.voices.head.flags = OP1F_DRUM_ENGINE_VOICES;
    strcpy(thump.voices.head.name, "thump");
    thump.more.count = 1;
    thump.more.values = SNAP_MORE;
    memset(&page, 0, sizeof page);
    page.bytes = 28;
    strcpy(page.name, "page");
    const void* whats[15] = {&tick, &crush, &thump, &bent, &plain, &layer, &page, &tick, &wide, &late, &many, &upper, &none, &outside, &tock};
    const unsigned kinds[15] = {8, 7, 12, 8, 7, 7, 12, 5, 8, 8, 8, 8, 8, 8, 8};
    for (unsigned a = 0; a < 15; ++a) {
        asks[a].kind = kinds[a];
        asks[a].bytes = ((const Op1fKindHead*)whats[a])->bytes;
        asks[a].what = whats[a];
    }
    card.bytes = 64;
    strcpy(card.name, "morepack");
    card.asks = asks;
    card.ask_count = 15;
    stranger = card;
    refused = card;
    op1f_cards_2.count = 2;
    op1f_cards_2.slots[0].card = &card;
    op1f_cards_2.slots[1].card = &refused;
    for (unsigned s = 0; s < 2; ++s) {
        op1f_cards_2.slots[s].first = 8;
        op1f_cards_2.slots[s].end = 0xfffffff0u;
    }
}

static int out[64];
static bool values_are(unsigned n, int a, int b = 0, int c = 0) {
    int want[3] = {a, b, c};
    for (unsigned k = 0; k < n && k < 3; ++k)
        if (out[k] != want[k]) return false;
    return true;
}
static unsigned hand(unsigned place, unsigned which, const void* table, unsigned at) {
    for (int& w : out) w = 0x7777;
    return op1f_more_hand(place, which, table, at, out);
}
static char text[2100];
static const char* member(unsigned place) {
    int n = op1f_more_member_text(place, text, sizeof text);
    if (n <= 0) text[0] = 0;
    return text;
}
static void frame_on() { calling = 1; inside_call = 0; }
static void input_on() { calling = 0; inside_call = 1; }
static void neither() { calling = 0; inside_call = 0; }

// Base 65: the LFO page's frame stand-in: counts its calls and drops the choice of `lfo_drop_place` (when not -1), as
// the page does for a choice that stops fitting.
static int lfo_frames, lfo_drop_place = -1;
static void lfo_frame() {
    ++lfo_frames;
    if (lfo_drop_place >= 0) op1f_more_lfo_drop((unsigned)lfo_drop_place, op1f_more_lfo_get((unsigned)lfo_drop_place));
}

// Base 65: the LFO page's fit stand-in: only (fits_place, fits_choice) fits; its calls counted.
static unsigned fits_place = 99, fits_choice;
static int fits_calls;
static int lfo_fits(unsigned place, unsigned choice) {
    ++fits_calls;
    return place == fits_place && choice == fits_choice;
}

int main() {
    setup();
    CHECK(op1f_more_1 == 1);

    // A pick gives the starts, and the member to the values unit.
    op1f_more_ride(0, 0, &tick, OP1F_MORE_PICKED);
    CHECK(hand(0, 0, &tick, 5) == 3 && values_are(3, 10, 0, 2000));
    CHECK(keeps_calls == 1 && keeps_place == 0 && !strcmp(keeps_text, "{\"engine\": {\"name\": \"tick\", \"values\": [10, 0, 2000]}}"));
    CHECK(lines == 0);
    CHECK(hand(0, 0, &bent, 5) == 0 && out[0] == 0x7777);                       // another table: nothing
    CHECK(hand(0, 1, &tick, 5) == 0);                                            // the effect part rides nothing

    // A loaded member's part taken by its name: held to range, a value that is not a whole number at its start.
    op1f_more_member_taken(1, "{\"engine\": {\"name\": \"tick\", \"values\": [500, -9, 1234.5]}}");
    op1f_more_ride(1, 0, &tick, OP1F_MORE_LOADED);
    CHECK(hand(1, 0, &tick, 5) == 3 && values_are(3, 100, -5, 2000));
    CHECK(keeps_calls == 1);                                                     // a load hands nothing
    op1f_more_member_taken(2, "{\"engine\": {\"name\": \"tock\", \"values\": [1, 2, 3000]}}");
    op1f_more_ride(2, 0, &tick, OP1F_MORE_LOADED);
    CHECK(hand(2, 0, &tick, 5) == 3 && values_are(3, 10, 0, 2000));            // another name: the starts
    op1f_more_member_taken(3, " { \"x\": [1, {\"a\": null}], \"engine\" : {\"values\": [7], \"name\": \"tick\", \"more\": true} } ");
    op1f_more_ride(3, 0, &tick, OP1F_MORE_LOADED);
    CHECK(hand(3, 0, &tick, 5) == 3 && values_are(3, 7, 0, 2000));             // a short list
    op1f_more_member_taken(3, "{\"engine\": {\"name\": \"tick\", \"values\": [\"x\", null, 3e3]}}");
    CHECK(hand(3, 0, &tick, 5) == 3 && values_are(3, 10, 0, 2000));             // taken again at once: none whole
    op1f_more_ride(4, 0, &tick, OP1F_MORE_LOADED);                               // the ride first, then the member
    op1f_more_member_taken(4, "{\"engine\": {\"name\": \"tick\", \"values\": [60, 1, 3000]}}");
    CHECK(hand(4, 0, &tick, 5) == 3 && values_are(3, 60, 1, 3000));
    op1f_more_member_taken(5, "{\"engine\": {\"name\": \"tick\", \"values\": [1, 2, 3000]}}");
    op1f_more_member_taken(5, 0);                                                // a file with no member: no part
    op1f_more_ride(5, 0, &tick, OP1F_MORE_LOADED);
    CHECK(hand(5, 0, &tick, 5) == 3 && values_are(3, 10, 0, 2000));

    // A part of a pack that is away, written back as it was beside the present one; replaced at a pick.
    const char* both = "{\"engine\": {\"name\": \"gone\", \"values\": [1, -2, 300]}, \"effect\": {\"name\": \"crush\", \"values\": [3, 4]}}";
    op1f_more_ride(6, 0, &tick, OP1F_MORE_PICKED);                               // the sound before (a stale ride)
    op1f_more_member_taken(6, both);
    op1f_more_ride(6, 0, 0, OP1F_MORE_LOADED);
    op1f_more_ride(6, 1, &crush, OP1F_MORE_LOADED);
    CHECK(!strcmp(member(6), both));
    CHECK(hand(6, 1, &crush, 5) == 2 && values_are(2, 3, 4));
    op1f_more_member_taken(7, "{\"engine\": {\"name\": \"gone\", \"values\": [1.5, 99999999999, -99999999999, 2]}}");
    CHECK(!strcmp(member(7), "{\"engine\": {\"name\": \"gone\", \"values\": [null, 2147483647, -2147483648, 2]}}"));
    int before = keeps_calls;
    op1f_more_ride(6, 0, &tick, OP1F_MORE_PICKED);
    CHECK(keeps_calls == before + 1 && keeps_place == 6);
    CHECK(!strcmp(keeps_text, "{\"engine\": {\"name\": \"tick\", \"values\": [10, 0, 2000]}, \"effect\": {\"name\": \"crush\", \"values\": [3, 4]}}"));
    op1f_more_ride(6, 1, 0, OP1F_MORE_PICKED);                                   // the unit's own effect picked
    CHECK(!strcmp(keeps_text, "{\"engine\": {\"name\": \"tick\", \"values\": [10, 0, 2000]}}") && hand(6, 1, &crush, 5) == 0);
    op1f_more_ride(6, 0, 0, OP1F_MORE_PICKED);
    CHECK(keeps_null && member(6)[0] == 0 && op1f_more_member_text(6, text, sizeof text) == 0);

    // op1f_more_set: held to range, the member handed once at the next frame however many values changed; nothing
    // handed for the same value.
    frame_on();
    int v = 0;
    before = keeps_calls;
    CHECK(op1f_more_set(&card, 0, 0, 0, 500) == 0 && op1f_more_get(&card, 0, 0, 0, &v) == 0 && v == 100);
    CHECK(op1f_more_set(&card, 0, 0, 2, -100) == 0 && op1f_more_get(&card, 0, 0, 2, &v) == 0 && v == 1000);
    CHECK(op1f_more_set(&card, 0, 0, 1, 4) == 0 && op1f_more_set(&card, 0, 0, 1, 0) == 0);
    CHECK(keeps_calls == before);                                                 // four sets in a frame: nothing yet
    op1f_more_frame();
    CHECK(keeps_calls == before + 1 && keeps_place == 0 && !strcmp(keeps_text, "{\"engine\": {\"name\": \"tick\", \"values\": [100, 0, 1000]}}"));
    op1f_more_frame();
    CHECK(keeps_calls == before + 1);                                             // once
    CHECK(op1f_more_set(&card, 0, 0, 2, 1000) == 0);
    op1f_more_frame();
    CHECK(keeps_calls == before + 1);                                             // the same value: nothing owed
    CHECK(hand(0, 0, &tick, 6) == 3 && values_are(3, 100, 0, 1000));            // handed from the next block
    keeps_answer = OP1F_NOT_NOW;                                                  // the values unit not ready: again at the next frame
    CHECK(op1f_more_set(&card, 0, 0, 1, 2) == 0);
    op1f_more_frame();
    CHECK(keeps_calls == before + 2);
    keeps_answer = 0;
    op1f_more_frame();
    CHECK(keeps_calls == before + 3 && !strcmp(keeps_text, "{\"engine\": {\"name\": \"tick\", \"values\": [100, 2, 1000]}}"));
    op1f_more_frame();
    CHECK(keeps_calls == before + 3);
    keeps_answer = OP1F_TOO_LARGE;                                                // refused: one line
    int lines_before = lines;
    CHECK(op1f_more_set(&card, 0, 0, 1, 0) == 0);
    op1f_more_frame();
    CHECK(lines == lines_before + 1 && keeps_calls == before + 4);
    CHECK(op1f_more_set(&card, 0, 0, 1, 1) == 0);
    op1f_more_frame();
    CHECK(lines == lines_before + 1 && keeps_calls == before + 5);
    keeps_answer = 0;
    mock_keeps_more_set = 0;                                                      // the values unit away
    before = keeps_calls;
    CHECK(op1f_more_set(&card, 0, 0, 1, 0) == 0 && op1f_more_get(&card, 0, 0, 1, &v) == 0 && v == 0);
    op1f_more_frame();
    CHECK(keeps_calls == before);
    mock_keeps_more_set = keeps_set;

    // A ride told again with no member taken since (the effects unit's second read at the start) keeps the values set;
    // a member taken for the ride's own name takes its values at once.
    op1f_more_member_taken(6, "{\"engine\": {\"name\": \"tick\", \"values\": [20, 1, 1500]}}");
    op1f_more_ride(6, 0, &tick, OP1F_MORE_LOADED);
    CHECK(hand(6, 0, &tick, 1) == 3 && values_are(3, 20, 1, 1500));
    CHECK(op1f_more_set(&card, 0, 6, 0, 30) == 0);
    op1f_more_ride(6, 0, &tick, OP1F_MORE_LOADED);
    CHECK(hand(6, 0, &tick, 1) == 3 && values_are(3, 30, 1, 1500));
    op1f_more_member_taken(6, "{\"engine\": {\"name\": \"tick\", \"values\": [40, 2, 1600]}}");
    CHECK(hand(6, 0, &tick, 1) == 3 && values_are(3, 40, 2, 1600));
    op1f_more_ride(6, 0, &tick, OP1F_MORE_LOADED);
    CHECK(hand(6, 0, &tick, 1) == 3 && values_are(3, 40, 2, 1600));
    op1f_more_frame();

    // A hand with no move, and a move for one block: an effect's in its own block.
    op1f_more_ride(0, 1, &crush, OP1F_MORE_PICKED);
    int handed[64], low[64], high[64];
    CHECK(op1f_more_wave_in(0, 1, 7, handed, low, high) == 2 && handed[0] == 8 && handed[1] == 500);
    CHECK(low[0] == 1 && high[0] == 16 && low[1] == 0 && high[1] == 1000);
    handed[0] = 20;                                                               // past its range: held
    handed[1] = 400;
    op1f_more_wave_out(0, 1, handed);
    CHECK(hand(0, 1, &crush, 7) == 2 && values_are(2, 16, 400));
    CHECK(hand(0, 1, &crush, 8) == 2 && values_are(2, 8, 500));
    CHECK(hand(0, 1, &crush, 6) == 2 && values_are(2, 8, 500));
    CHECK(op1f_more_wave_in(0, 1, 8, handed, low, high) == 2);
    op1f_more_wave_out(0, 1, handed);                                             // nothing changed: no move
    CHECK(hand(0, 1, &crush, 8) == 2 && values_are(2, 8, 500));

    // An engine's at the next render, every voice of it.
    CHECK(hand(0, 0, &tick, 7) == 3 && values_are(3, 100, 0, 1000));            // the render of block 7
    CHECK(op1f_more_wave_in(0, 0, 7, handed, low, high) == 3 && handed[0] == 100 && handed[1] == 0 && handed[2] == 1000);
    handed[1] = -3;
    handed[2] = 70000;                                                            // held to 66535
    op1f_more_wave_out(0, 0, handed);
    CHECK(hand(0, 0, &tick, 7) == 3 && values_are(3, 100, 0, 1000));            // another voice of block 7: not yet
    CHECK(hand(0, 0, &tick, 8) == 3 && values_are(3, 100, -3, 66535));
    CHECK(hand(0, 0, &tick, 8) == 3 && values_are(3, 100, -3, 66535));          // every voice of block 8
    CHECK(hand(0, 0, &tick, 9) == 3 && values_are(3, 100, 0, 1000));            // one block only
    CHECK(hand(0, 0, &tick, 10) == 3);                                           // the wave after the count moved on:
    CHECK(op1f_more_wave_in(0, 0, 11, handed, low, high) == 3);                  // the renders of block 11 have it
    handed[0] = 50;
    op1f_more_wave_out(0, 0, handed);
    CHECK(hand(0, 0, &tick, 11) == 3 && values_are(3, 50, 0, 1000));
    CHECK(hand(0, 0, &tick, 12) == 3 && values_are(3, 100, 0, 1000));
    op1f_more_ride(7, 0, &tick, OP1F_MORE_PICKED);                               // no render yet: no move
    CHECK(op1f_more_wave_in(7, 0, 3, handed, low, high) == 3);
    handed[0] = 0;
    op1f_more_wave_out(7, 0, handed);
    CHECK(hand(7, 0, &tick, 3) == 3 && values_are(1, 10) && hand(7, 0, &tick, 4) == 3 && values_are(1, 10));
    CHECK(op1f_more_wave_in(5, 1, 3, handed, low, high) == 0);                   // no effect with more values there
    op1f_more_ride(8, 0, &thump, OP1F_MORE_PICKED);                              // a drum engine that sounds
    CHECK(hand(8, 0, &thump, 3) == 1 && out[0] == 3);

    // Heard: the hand's values with the move, then as set once eight blocks have gone by.
    frame_on();
    CHECK(hand(0, 0, &tick, 8) == 3);                                            // block 8 again: the move of 7 is gone (the wave of 11 since)
    CHECK(hand(0, 0, &tick, 11) == 3 && values_are(3, 50, 0, 1000));
    CHECK(op1f_more_heard(&card, 0, 0, 0, &v) == 0 && v == 50);
    CHECK(op1f_more_heard(&card, 1, 0, 0, &v) == 0 && v == 8);
    input_on();
    CHECK(op1f_more_heard(&card, 0, 0, 0, &v) == 0 && v == 50);                 // from the input function too
    frame_on();
    mock_clock += HEARD_CYCLES + 1u;
    CHECK(op1f_more_heard(&card, 0, 0, 0, &v) == 0 && v == 100);
    op1f_more_frame();
    CHECK(heard[0].live == 0 && masks_open == 0);
    mock_clock -= HEARD_CYCLES + 1u;                                              // a clock come round: still as set
    CHECK(op1f_more_heard(&card, 0, 0, 0, &v) == 0 && v == 100);
    CHECK(hand(4, 0, &tick, 1) == 3);
    op1f_more_ride(4, 0, 0, OP1F_MORE_PICKED);                                   // the ride ended: not here
    CHECK(op1f_more_heard(&card, 0, 4, 0, &v) == OP1F_NOT_HERE);

    // Every answer of the three helpers.
    frame_on();
    CHECK(op1f_more_get(&stranger, 0, 0, 0, &v) == OP1F_BAD_NAME && op1f_more_set(&stranger, 0, 0, 0, 1) == OP1F_BAD_NAME &&
          op1f_more_heard(&stranger, 0, 0, 0, &v) == OP1F_BAD_NAME);
    CHECK(op1f_more_get(&refused, 0, 0, 0, &v) == OP1F_BAD_NAME);
    CHECK(op1f_more_get(0, 0, 0, 0, &v) == OP1F_BAD_NAME);
    neither();
    CHECK(op1f_more_get(&card, 0, 0, 0, &v) == OP1F_NOT_NOW && op1f_more_heard(&card, 0, 0, 0, &v) == OP1F_NOT_NOW &&
          op1f_more_set(&card, 0, 0, 0, 1) == OP1F_NOT_NOW);
    input_on();
    CHECK(op1f_more_get(&card, 0, 0, 0, &v) == 0 && v == 100 && op1f_more_set(&card, 0, 0, 0, 1) == OP1F_NOT_NOW);
    frame_on();
    CHECK(op1f_more_get(&card, 15, 0, 0, &v) == OP1F_BAD_NAME && op1f_more_get(&card, 40, 0, 0, &v) == OP1F_BAD_NAME);
    CHECK(op1f_more_get(&card, 4, 0, 0, &v) == OP1F_BAD_NAME);                   // an effect with no more values
    CHECK(op1f_more_get(&card, 5, 0, 0, &v) == OP1F_BAD_NAME);                   // a layer
    CHECK(op1f_more_get(&card, 6, 8, 0, &v) == OP1F_BAD_NAME);                   // a drum engine of a page alone
    CHECK(op1f_more_get(&card, 7, 0, 0, &v) == OP1F_BAD_NAME);                   // a kind with no values
    CHECK(op1f_more_get(&card, 12, 0, 0, &v) == OP1F_BAD_NAME);                  // a count of 0
    CHECK(op1f_more_get(&card, 0, 0, 3, &v) == OP1F_BAD_NAME && op1f_more_set(&card, 0, 0, 3, 1) == OP1F_BAD_NAME);
    CHECK(op1f_more_get(&card, 0, 8, 0, &v) == OP1F_BAD_NAME && op1f_more_get(&card, 0, 16, 0, &v) == OP1F_BAD_NAME);
    CHECK(op1f_more_get(&card, 2, 0, 0, &v) == OP1F_BAD_NAME && op1f_more_get(&card, 2, 16, 0, &v) == OP1F_BAD_NAME);
    CHECK(op1f_more_get(&card, 1, 17, 0, &v) == OP1F_BAD_NAME && op1f_more_get(&card, 1, 32, 0, &v) == OP1F_BAD_NAME);
    CHECK(op1f_more_get(&card, 2, 8, 0, &v) == 0 && v == 3);
    CHECK(op1f_more_get(&card, 0, 0, 0, 0) == OP1F_BAD_NAME && op1f_more_heard(&card, 0, 0, 0, 0) == OP1F_BAD_NAME);
    CHECK(op1f_more_get(&card, 0, 4, 0, &v) == OP1F_NOT_HERE && op1f_more_set(&card, 0, 4, 0, 1) == OP1F_NOT_HERE &&
          op1f_more_heard(&card, 0, 4, 0, &v) == OP1F_NOT_HERE);
    CHECK(op1f_more_get(&card, 1, 3, 0, &v) == OP1F_NOT_HERE && op1f_more_get(&card, 2, 9, 0, &v) == OP1F_NOT_HERE);
    CHECK(op1f_more_set(&card, 2, 8, 0, 99) == 0 && hand(8, 0, &thump, 4) == 1 && out[0] == 10);

    // A broken tail: used without its more values, one line at its first sight (none from an input function).
    input_on();
    lines_before = lines;
    CHECK(op1f_more_get(&card, 3, 0, 0, &v) == OP1F_BAD_NAME && lines == lines_before);
    frame_on();
    before = keeps_calls;
    op1f_more_ride(5, 0, &bent, OP1F_MORE_PICKED);
    CHECK(lines == lines_before + 1 && strstr(last_line, "'bent' of 'morepack'") && strstr(last_line, "value 1's name is taken"));
    CHECK(hand(5, 0, &bent, 1) == 0 && keeps_calls == before + 1 && keeps_null);
    op1f_more_ride(4, 0, &bent, OP1F_MORE_PICKED);
    CHECK(op1f_more_get(&card, 3, 5, 0, &v) == OP1F_BAD_NAME && lines == lines_before + 1);
    const struct { unsigned ask; const void* table; const char* said; } broken[] = {
        {8, &wide, "value 0's range is not in order"}, {9, &late, "value 0's start is outside its range"},
        {10, &many, "it declares 65, at most 64"}, {11, &upper, "value 0's name breaks the rule"},
        {13, &outside, "not inside its pack"}};
    for (const auto& b : broken) {
        lines_before = lines;
        op1f_more_ride(1, 0, b.table, OP1F_MORE_LOADED);
        op1f_more_ride(2, 0, b.table, OP1F_MORE_PICKED);
        CHECK(lines == lines_before + 1 && strstr(last_line, b.said));
        CHECK(hand(1, 0, b.table, 1) == 0 && op1f_more_get(&card, b.ask, 1, 0, &v) == OP1F_BAD_NAME);
    }
    lines_before = lines;
    op1f_more_ride(3, 0, &none, OP1F_MORE_PICKED);                               // tables with none: no line
    op1f_more_ride(3, 1, &plain, OP1F_MORE_PICKED);
    op1f_more_ride(2, 1, &layer, OP1F_MORE_PICKED);
    op1f_more_ride(12, 0, &page, OP1F_MORE_PICKED);
    op1f_more_ride(13, 0, &tick, OP1F_MORE_PICKED);                              // a synth engine at a drum place
    op1f_more_ride(12, 0, &stranger, OP1F_MORE_PICKED);                          // no card's ask
    CHECK(lines == lines_before && hand(3, 0, &none, 1) == 0 && hand(3, 1, &plain, 1) == 0 && hand(2, 1, &layer, 1) == 0);
    CHECK(hand(12, 0, &page, 1) == 0 && hand(13, 0, &tick, 1) == 0);

    // The master: an effect alone.
    before = keeps_calls;
    op1f_more_ride(16, 0, &tick, OP1F_MORE_PICKED);
    CHECK(keeps_calls == before && hand(16, 0, &tick, 1) == 0);
    op1f_more_ride(16, 1, &crush, OP1F_MORE_PICKED);
    CHECK(hand(16, 1, &crush, 1) == 2 && values_are(2, 8, 500));
    CHECK(keeps_place == 16 && !strcmp(keeps_text, "{\"effect\": {\"name\": \"crush\", \"values\": [8, 500]}}"));
    op1f_more_member_taken(16, "{\"engine\": {\"name\": \"tick\", \"values\": [1, 2, 3]}, \"effect\": {\"name\": \"crush\", \"values\": [2, 9]}}");
    CHECK(!strcmp(member(16), "{\"effect\": {\"name\": \"crush\", \"values\": [2, 9]}}"));
    CHECK(op1f_more_wave_in(16, 1, 1, handed, low, high) == 0);
    CHECK(op1f_more_get(&card, 1, 16, 1, &v) == 0 && v == 9 && op1f_more_set(&card, 1, 16, 0, 4) == 0);
    CHECK(op1f_more_get(&card, 0, 16, 0, &v) == OP1F_BAD_NAME);
    op1f_more_ride(17, 1, &crush, OP1F_MORE_PICKED);                             // no place 17
    CHECK(hand(17, 1, &crush, 1) == 0 && op1f_more_wave_in(16, 0, 1, handed, low, high) == 0);

    // A preset with another engine lands while the old ride's write is owed: the loaded member stands. Place 0 rides
    // tick (A) and crush; the member of tock (B) is taken before the units tell their rides.
    op1f_more_frame();
    frame_on();
    before = keeps_calls;
    keeps_answer = OP1F_NOT_NOW;                                                  // A's write refused, owed
    CHECK(op1f_more_set(&card, 0, 0, 0, 77) == 0);
    op1f_more_frame();
    CHECK(keeps_calls == before + 1);
    keeps_answer = 0;
    op1f_more_member_taken(0, "{\"engine\": {\"name\": \"tock\", \"values\": [6]}}");   // the next frame: the load first
    op1f_more_frame();
    CHECK(keeps_calls == before + 1);                                             // A's write dropped
    CHECK(!strcmp(member(0), "{\"engine\": {\"name\": \"tock\", \"values\": [6]}}"));
    CHECK(op1f_more_set(&card, 0, 0, 1, 3) == 0);                                 // the pack's frame, A still told
    op1f_more_frame();
    CHECK(keeps_calls == before + 2 && keeps_place == 0 && !strcmp(keeps_text, "{\"engine\": {\"name\": \"tock\", \"values\": [6]}}"));
    CHECK(op1f_more_set(&card, 1, 0, 0, 2) == 0);                                 // the effect part too: the member has none
    op1f_more_frame();
    CHECK(keeps_calls == before + 3 && !strcmp(keeps_text, "{\"engine\": {\"name\": \"tock\", \"values\": [6]}}"));
    op1f_more_ride(0, 0, &tock, OP1F_MORE_LOADED);                                // the engines unit tells the load's ride
    CHECK(hand(0, 0, &tock, 1) == 1 && out[0] == 6 && hand(0, 0, &tick, 1) == 0);
    op1f_more_ride(0, 1, &crush, OP1F_MORE_LOADED);                               // the effects unit, its apply come late
    CHECK(hand(0, 1, &crush, 1) == 2 && values_are(2, 8, 500));
    CHECK(!strcmp(member(0), "{\"engine\": {\"name\": \"tock\", \"values\": [6]}, \"effect\": {\"name\": \"crush\", \"values\": [8, 500]}}"));
    CHECK(op1f_more_set(&card, 14, 0, 0, 2) == 0);
    op1f_more_frame();
    CHECK(keeps_calls == before + 4 && !strcmp(keeps_text, "{\"engine\": {\"name\": \"tock\", \"values\": [2]}, \"effect\": {\"name\": \"crush\", \"values\": [8, 500]}}"));

    // A string not in order is zero ended all the same: the text ends in it, a control character, a bad escape.
    {
        const char* broken_strings[] = {"\"tic", "\"ti\\u12\"", "\"ti\x01" "ck\"", "\"ti\\qck\"", "\"ti\\"};
        for (const char* t : broken_strings) {
            char got[17];
            memset(got, 'x', sizeof got);
            Scan s = {t, 0};
            CHECK(string_in(&s, got, sizeof got) == 0 && s.bad && strlen(got) <= 3u && (got[0] == 't' || got[0] == 0));
        }
        char got[17];
        memset(got, 'x', sizeof got);
        Scan s = {"\"abcdefghijklmnopqrstuvwxyz", 0};
        CHECK(string_in(&s, got, sizeof got) == 0 && s.bad && got[16] == 0 && strlen(got) == 16u);
        memset(got, 'x', sizeof got);
        Scan whole = {"\"ti\\n\\u00e9\" ", 0};
        CHECK(string_in(&whole, got, sizeof got) == 0 && !whole.bad && !strcmp(got, "ti"));
        lines_before = lines;
        op1f_more_member_taken(15, "{\"engine\": {\"name\": \"tic");
        op1f_more_member_taken(15, "{\"engine\": {\"name\": \"ti\\u12\", \"values\": [1]}}");
        CHECK(lines == lines_before + 2 && op1f_more_member_text(15, text, sizeof text) == 0);
        op1f_more_member_taken(15, "{\"engine\": {\"name\": \"ti\\nck\", \"values\": [1]}}");    // in order, but no name of the rule
        CHECK(lines == lines_before + 2 && op1f_more_member_text(15, text, sizeof text) == 0);
    }

    // The member's text: a short room, no part; a member that is not in order: no part, one line.
    CHECK(op1f_more_member_text(0, text, 10) == OP1F_TOO_LARGE && text[0] == 0);
    int length = op1f_more_member_text(0, text, sizeof text);
    CHECK(length == (int)strlen(text) && text[0] == '{');
    CHECK(op1f_more_member_text(14, text, sizeof text) == 0 && text[0] == 0);
    lines_before = lines;
    op1f_more_member_taken(14, "{\"engine\": {\"name\": \"gone\", \"values\": [1, 2}");
    CHECK(lines == lines_before + 1 && op1f_more_member_text(14, text, sizeof text) == 0);
    op1f_more_member_taken(14, "{\"engine\": {\"name\": \"Gone\", \"values\": [1]}} x");
    CHECK(lines == lines_before + 2 && op1f_more_member_text(14, text, sizeof text) == 0);
    op1f_more_member_taken(14, "{\"engine\": {\"name\": \"Gone\", \"values\": [1]}}");     // a name outside the rule: no part
    CHECK(lines == lines_before + 2 && op1f_more_member_text(14, text, sizeof text) == 0);
    CHECK(masks_open == 0);

    // Base 65: the choice of the place's own LFO. Place 2 rides tick (3 more values) and crush (2).
    frame_on();
    op1f_more_ride(2, 0, &tick, OP1F_MORE_PICKED);
    op1f_more_ride(2, 1, &crush, OP1F_MORE_PICKED);
    op1f_more_frame();
    const Op1fParam* decl = 0;
    CHECK(op1f_more_lfo_count(2, 0, &decl) == 3 && decl == TICK_MORE && op1f_more_lfo_count(2, 1, &decl) == 2 && decl == CRUSH_MORE);
    CHECK(op1f_more_lfo_count(2, 2, &decl) == 0 && decl == 0 && op1f_more_lfo_count(3, 0, 0) == 0 && op1f_more_lfo_count(17, 1, 0) == 0);
    CHECK(op1f_more_lfo_count(8, 0, 0) == 1);                                    // a drum engine that sounds
    CHECK(op1f_more_lfo_get(2) == 0 && op1f_more_lfo_get(16) == 0 && op1f_more_lfo_get(99) == 0);
    before = keeps_calls;
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_ENGINE + 2) == 0 && op1f_more_lfo_get(2) == 3);
    CHECK(keeps_calls == before);                                                 // owed: handed at the next frame
    op1f_more_frame();
    CHECK(keeps_calls == before + 1 && keeps_place == 2 && masks_open == 0 &&
          !strcmp(keeps_text, "{\"engine\": {\"name\": \"tick\", \"values\": [10, 0, 2000], \"lfo\": 2}, \"effect\": {\"name\": \"crush\", \"values\": [8, 500]}}"));
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_ENGINE + 3) == OP1F_BAD_VALUE && op1f_more_lfo_set(2, OP1F_LFO_MORE_EFFECT + 2) == OP1F_BAD_VALUE);
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_LAST + 1) == OP1F_BAD_VALUE && op1f_more_lfo_set(2, OP1F_LFO_MORE_NOT_THE_PLACES) == OP1F_BAD_VALUE);
    CHECK(op1f_more_lfo_set(3, OP1F_LFO_MORE_ENGINE) == OP1F_BAD_VALUE && op1f_more_lfo_set(3, OP1F_LFO_MORE_EFFECT) == OP1F_BAD_VALUE);   // rides none
    CHECK(op1f_more_lfo_set(16, OP1F_LFO_MORE_EFFECT) == OP1F_BAD_VALUE && op1f_more_lfo_set(16, 0) == OP1F_BAD_VALUE && op1f_more_lfo_get(16) == 0);
    CHECK(op1f_more_lfo_get(2) == 3);                                             // refused: as it was
    CHECK(op1f_more_lfo_set(8, OP1F_LFO_MORE_ENGINE) == 0 && op1f_more_lfo_get(8) == 1 && op1f_more_lfo_set(8, 0) == 0);
    op1f_more_frame();

    // One part at a time: the effect's choice clears the engine's; the same choice owes nothing.
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_EFFECT + 1) == 0 && op1f_more_lfo_get(2) == 66);
    op1f_more_frame();
    CHECK(!strcmp(keeps_text, "{\"engine\": {\"name\": \"tick\", \"values\": [10, 0, 2000]}, \"effect\": {\"name\": \"crush\", \"values\": [8, 500], \"lfo\": 1}}"));
    before = keeps_calls;
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_EFFECT + 1) == 0);
    op1f_more_frame();
    CHECK(keeps_calls == before);

    // A ride of the other part leaves the choice; a PICKED ride of its part drops it (the same effect picked again too).
    op1f_more_ride(2, 0, &tock, OP1F_MORE_PICKED);
    CHECK(op1f_more_lfo_get(2) == 66);
    op1f_more_ride(2, 1, &crush, OP1F_MORE_PICKED);
    CHECK(op1f_more_lfo_get(2) == 0 && !strcmp(keeps_text, "{\"engine\": {\"name\": \"tock\", \"values\": [4]}, \"effect\": {\"name\": \"crush\", \"values\": [8, 500]}}"));
    // A LOADED ride of the same table told again keeps it; one of another table drops it.
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_ENGINE) == 0);
    op1f_more_ride(2, 0, &tock, OP1F_MORE_LOADED);
    CHECK(op1f_more_lfo_get(2) == 1);
    op1f_more_ride(2, 0, &tick, OP1F_MORE_LOADED);
    CHECK(op1f_more_lfo_get(2) == 0);
    op1f_more_frame();

    // The member with "lfo": its round trip through a load (the member first, then the rides).
    op1f_more_ride(2, 0, &tick, OP1F_MORE_PICKED);
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_ENGINE + 1) == 0);
    op1f_more_frame();
    char saved[2100];
    snprintf(saved, sizeof saved, "%s", keeps_text);
    CHECK(!strcmp(saved, "{\"engine\": {\"name\": \"tick\", \"values\": [10, 0, 2000], \"lfo\": 1}, \"effect\": {\"name\": \"crush\", \"values\": [8, 500]}}"));
    op1f_more_ride(2, 0, &tock, OP1F_MORE_PICKED);                               // another sound on the place
    CHECK(op1f_more_lfo_get(2) == 0);
    before = keeps_calls;
    op1f_more_member_taken(2, saved);
    CHECK(op1f_more_lfo_get(2) == 0 && !strcmp(member(2), saved));               // tock rides yet: the kept part's text
    op1f_more_ride(2, 0, &tick, OP1F_MORE_LOADED);
    CHECK(op1f_more_lfo_get(2) == OP1F_LFO_MORE_ENGINE + 1);
    op1f_more_ride(2, 1, &crush, OP1F_MORE_LOADED);
    op1f_more_ride(2, 0, &tick, OP1F_MORE_LOADED);                               // told again: kept
    CHECK(op1f_more_lfo_get(2) == OP1F_LFO_MORE_ENGINE + 1 && !strcmp(member(2), saved));
    op1f_more_frame();
    CHECK(keeps_calls == before);                                                 // a load hands nothing
    op1f_more_member_taken(2, "{\"effect\": {\"name\": \"crush\", \"values\": [3, 4], \"lfo\": 0}}");
    CHECK(op1f_more_lfo_get(2) == OP1F_LFO_MORE_EFFECT);                          // at once: the ride has its name
    op1f_more_member_taken(2, "{\"effect\": {\"name\": \"crush\", \"values\": [3, 4], \"lfo\": 2}}");
    CHECK(op1f_more_lfo_get(2) == 0);                                             // not below the count: none
    op1f_more_member_taken(2, "{\"effect\": {\"name\": \"crush\", \"values\": [3, 4], \"lfo\": -1}}");
    CHECK(op1f_more_lfo_get(2) == 0);
    op1f_more_member_taken(2, "{\"effect\": {\"name\": \"crush\", \"values\": [3, 4], \"lfo\": 0.5}}");
    CHECK(op1f_more_lfo_get(2) == 0 && strstr(member(2), "lfo") == 0);
    op1f_more_member_taken(2, "{\"effect\": {\"name\": \"crush\", \"values\": [3, 4], \"lfo\": [0]}}");
    CHECK(op1f_more_lfo_get(2) == 0 && !strcmp(member(2), "{\"effect\": {\"name\": \"crush\", \"values\": [3, 4]}}"));

    // A kept part of a pack that is away writes its "lfo" back as loaded; a choice set on the place takes it out. Two
    // parts with "lfo" in a member: the engine's is kept.
    const char* away = "{\"engine\": {\"name\": \"gone\", \"values\": [1, 2], \"lfo\": 1}, \"effect\": {\"name\": \"crush\", \"values\": [3, 4]}}";
    op1f_more_member_taken(2, away);
    op1f_more_ride(2, 0, 0, OP1F_MORE_LOADED);
    op1f_more_ride(2, 1, &crush, OP1F_MORE_LOADED);
    CHECK(op1f_more_lfo_get(2) == 0 && !strcmp(member(2), away));
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_EFFECT + 1) == 0);
    CHECK(!strcmp(member(2), "{\"engine\": {\"name\": \"gone\", \"values\": [1, 2]}, \"effect\": {\"name\": \"crush\", \"values\": [3, 4], \"lfo\": 1}}"));
    op1f_more_member_taken(2, "{\"engine\": {\"name\": \"gone\", \"values\": [1], \"lfo\": 0}, \"effect\": {\"name\": \"crush\", \"values\": [3, 4], \"lfo\": 1}}");
    CHECK(op1f_more_lfo_get(2) == 0 && !strcmp(member(2), "{\"engine\": {\"name\": \"gone\", \"values\": [1], \"lfo\": 0}, \"effect\": {\"name\": \"crush\", \"values\": [3, 4]}}"));
    op1f_more_frame();

    // The longest member, "lfo" in it, fits the unit's room for the values unit.
    {
        static char longest[4200];
        Out o = {longest, 0, sizeof longest, 0};
        out_text(&o, "{\"engine\": {\"name\": \"abcdefghijklmno\", \"values\": [");
        for (unsigned k = 0; k < 64; ++k) out_text(&o, k ? ", -2147483648" : "-2147483648");
        out_text(&o, "], \"lfo\": -2147483648}, \"effect\": {\"name\": \"abcdefghijklmn_\", \"values\": [");
        for (unsigned k = 0; k < 64; ++k) out_text(&o, k ? ", -2147483648" : "-2147483648");
        out_text(&o, "]}}");
        longest[o.used] = 0;
        op1f_more_member_taken(10, longest);
        int n = op1f_more_member_text(10, text, sizeof text);
        CHECK(n > 0 && n + 1 <= (int)TEXT_ROOM && !strcmp(text, longest));
        keeps_answer = 0;
        before = keeps_calls;
        tell_keeps(10);
        CHECK(keeps_calls == before + 1 && !strcmp(keeps_text, longest));
    }

    // The LFO's moves, taken whole by the part's next hand and cleared. Place 4 rides tick: attack 0..100 from 10, mode
    // -5..5 from 0, depth 1000..66535 (a span of 65535) from 2000.
    op1f_more_ride(4, 0, &tick, OP1F_MORE_PICKED);
    int lfo_a = 0, lfo_b = 0, lfo_c = 0, lfo_d = 0, lfo_e = 0;                  // five LFOs' blocks
    op1f_more_lfo_move(4, 0, &lfo_a, 0, 16384);                                   // +50
    op1f_more_lfo_move(4, 0, &lfo_b, 0, -8192);                                   // -25: two sources on one value, summed
    CHECK(hand(4, 0, &tick, 1) == 3 && values_are(3, 35, 0, 2000));
    CHECK(hand(4, 0, &tick, 1) == 3 && values_are(3, 10, 0, 2000));            // cleared after one hand
    op1f_more_lfo_move(4, 0, &lfo_a, 0, 16384);
    op1f_more_lfo_move(4, 0, &lfo_a, 0, 8192);                                    // the source's newer move replaces its older
    CHECK(hand(4, 0, &tick, 2) == 3 && values_are(3, 35, 0, 2000));
    op1f_more_lfo_move(4, 0, &lfo_a, 1, 6554);                                    // mode +2, the oldest
    op1f_more_lfo_move(4, 0, &lfo_b, 0, 3277);                                    // +10 each
    op1f_more_lfo_move(4, 0, &lfo_c, 0, 3277);
    op1f_more_lfo_move(4, 0, &lfo_d, 0, 3277);
    op1f_more_lfo_move(4, 0, &lfo_e, 0, 3277);                                    // a fifth source: the oldest goes
    CHECK(hand(4, 0, &tick, 3) == 3 && values_are(3, 50, 0, 2000));
    op1f_more_lfo_move(4, 0, &lfo_a, 1, 6554);                                    // mode +2
    op1f_more_lfo_move(4, 0, &lfo_b, 0, 3277);
    op1f_more_lfo_move(4, 0, &lfo_c, 0, 3277);
    op1f_more_lfo_move(4, 0, &lfo_d, 0, 3277);
    op1f_more_lfo_move(4, 0, &lfo_a, 1, 6554);                                    // a's newer move: b is the oldest now
    op1f_more_lfo_move(4, 0, &lfo_e, 0, 3277);
    CHECK(hand(4, 0, &tick, 4) == 3 && values_are(3, 40, 2, 2000));
    op1f_more_lfo_move(4, 0, &lfo_a, 0, 32767);
    op1f_more_lfo_move(4, 0, &lfo_b, 0, 32767);                                   // 10 + 99 + 99: held to 100
    op1f_more_lfo_move(4, 0, &lfo_c, 1, -32768);                                  // 0 - 10: held to -5
    CHECK(hand(4, 0, &tick, 5) == 3 && values_are(3, 100, -5, 2000));
    frame_on();
    CHECK(op1f_more_set(&card, 0, 4, 2, 1000) == 0);                              // depth at its low
    op1f_more_lfo_move(4, 0, &lfo_a, 2, 32767);                                   // full scale on a span of 65535: +65533
    CHECK(hand(4, 0, &tick, 6) == 3 && out[2] == 66533);
    CHECK(op1f_more_heard(&card, 0, 4, 2, &v) == 0 && v == 66533);              // heard with the LFO's move
    op1f_more_lfo_move(4, 0, &lfo_a, 2, 40000);                                   // past 16 bits: held to 32767
    CHECK(hand(4, 0, &tick, 6) == 3 && out[2] == 66533);
    CHECK(op1f_more_set(&card, 0, 4, 2, 66535) == 0);                             // at its high
    op1f_more_lfo_move(4, 0, &lfo_a, 2, -32768);                                  // -65535
    CHECK(hand(4, 0, &tick, 7) == 3 && out[2] == 1000);
    op1f_more_lfo_move(4, 0, &lfo_a, 2, -32768);
    op1f_more_lfo_move(4, 0, &lfo_b, 2, -32768);                                  // two: held to the low
    CHECK(hand(4, 0, &tick, 7) == 3 && out[2] == 1000);
    op1f_more_lfo_move(4, 0, &lfo_a, 64, 32767);                                  // no such value, place, part: nothing
    op1f_more_lfo_move(16, 1, &lfo_a, 0, 32767);
    op1f_more_lfo_move(4, 2, &lfo_a, 0, 32767);
    CHECK(hand(4, 0, &tick, 8) == 3 && values_are(3, 10, 0, 66535));
    // After a wave's move, on the effect's part alone.
    op1f_more_ride(4, 1, &crush, OP1F_MORE_PICKED);
    CHECK(op1f_more_wave_in(4, 1, 9, handed, low, high) == 2);
    handed[1] = 900;
    op1f_more_wave_out(4, 1, handed);
    op1f_more_lfo_move(4, 1, &lfo_a, 1, -16384);                                  // -500 from the wave's 900
    op1f_more_lfo_move(4, 0, &lfo_b, 0, 16384);                                   // the engine's: +50
    CHECK(hand(4, 1, &crush, 9) == 2 && values_are(2, 8, 400));
    CHECK(hand(4, 0, &tick, 9) == 3 && values_are(1, 60));
    op1f_more_lfo_move(4, 1, &lfo_a, 1, 32767);
    CHECK(hand(4, 1, &tick, 9) == 0 && hand(4, 1, &crush, 9) == 2 && values_are(2, 8, 900));   // a hand of another table clears them too

    // The frame calls the LFO page's frame first, when it is there: a choice it drops is handed in the same frame.
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_EFFECT) == 0);
    op1f_more_frame();
    CHECK(lfo_frames == 0);                                                       // away: not called
    mock_lfo_more_frame = lfo_frame;
    op1f_more_frame();
    CHECK(lfo_frames == 1 && op1f_more_lfo_get(2) == OP1F_LFO_MORE_EFFECT);
    lfo_drop_place = 2;
    before = keeps_calls;
    op1f_more_frame();
    CHECK(lfo_frames == 2 && op1f_more_lfo_get(2) == 0 && keeps_calls == before + 1 && keeps_place == 2 && strstr(keeps_text, "lfo") == 0);
    mock_lfo_more_frame = 0;
    lfo_drop_place = -1;

    // A drop is a compare and clear under the mask: a choice set since the caller read the word is kept, and owes nothing.
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_EFFECT + 1) == 0);
    op1f_more_frame();
    before = keeps_calls;
    CHECK(op1f_more_lfo_drop(2, OP1F_LFO_MORE_EFFECT) == 0 && op1f_more_lfo_get(2) == OP1F_LFO_MORE_EFFECT + 1);   // a newer choice: kept
    op1f_more_frame();
    CHECK(keeps_calls == before);
    CHECK(op1f_more_lfo_drop(2, OP1F_LFO_MORE_EFFECT + 1) == 1 && op1f_more_lfo_get(2) == 0);
    op1f_more_frame();
    CHECK(keeps_calls == before + 1 && keeps_place == 2 && strstr(keeps_text, "lfo") == 0);
    CHECK(op1f_more_lfo_drop(2, 0) == 0 && op1f_more_lfo_drop(16, OP1F_LFO_MORE_EFFECT) == 0 && op1f_more_lfo_drop(99, 1) == 0);
    // A ride that drops its part's choice does so under the mask too: the key thread's choice set between is kept.
    op1f_more_ride(2, 0, &tick, OP1F_MORE_PICKED);
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_ENGINE + 2) == 0);
    unsigned masks_before = masks_taken;
    key_place = 2;
    key_choice = OP1F_LFO_MORE_ENGINE;                                            // tock's one more value
    op1f_more_ride(2, 0, &tock, OP1F_MORE_LOADED);                                // another table: drops tick's choice
    CHECK(key_place == -1 && op1f_more_lfo_get(2) == OP1F_LFO_MORE_ENGINE && masks_taken > masks_before);
    masks_before = masks_taken;
    op1f_more_ride(2, 0, &tick, OP1F_MORE_LOADED);                                // no key between: dropped, under one mask
    CHECK(op1f_more_lfo_get(2) == 0 && masks_taken == masks_before + 1 && masks_open == 0);
    op1f_more_frame();

    // The pack's helpers: the card and the thread held as op1f_more_get's and op1f_more_set's.
    unsigned choice = 99;
    frame_on();
    CHECK(op1f_lfo_more_set(&card, 2, OP1F_LFO_MORE_EFFECT + 1) == 0 && op1f_lfo_more_get(&card, 2, &choice) == 0 && choice == 66);
    input_on();
    CHECK(op1f_lfo_more_get(&card, 2, &choice) == 0 && choice == 66 && op1f_lfo_more_set(&card, 2, 0) == 0 && op1f_more_lfo_get(2) == 0);
    neither();
    CHECK(op1f_lfo_more_get(&card, 2, &choice) == OP1F_NOT_NOW && op1f_lfo_more_set(&card, 2, 66) == OP1F_NOT_NOW && op1f_more_lfo_get(2) == 0);
    frame_on();
    CHECK(op1f_lfo_more_get(&stranger, 2, &choice) == OP1F_BAD_NAME && op1f_lfo_more_set(&refused, 2, 66) == OP1F_BAD_NAME &&
          op1f_lfo_more_get(0, 2, &choice) == OP1F_BAD_NAME);
    CHECK(op1f_lfo_more_get(&card, 16, &choice) == OP1F_BAD_NAME && op1f_lfo_more_set(&card, 16, 0) == OP1F_BAD_NAME &&
          op1f_lfo_more_get(&card, 2, 0) == OP1F_BAD_NAME);
    CHECK(op1f_lfo_more_set(&card, 2, OP1F_LFO_MORE_EFFECT + 2) == OP1F_BAD_VALUE && op1f_lfo_more_set(&card, 3, OP1F_LFO_MORE_ENGINE) == OP1F_BAD_VALUE);
    // With the LFO page's side there, a choice that does not fit the place's LFO now is refused; 0 is not asked.
    mock_lfo_more_fits_now = lfo_fits;
    fits_place = 2;
    fits_choice = OP1F_LFO_MORE_EFFECT;
    CHECK(op1f_lfo_more_set(&card, 2, OP1F_LFO_MORE_EFFECT + 1) == OP1F_BAD_VALUE && op1f_more_lfo_get(2) == 0);
    CHECK(op1f_lfo_more_set(&card, 2, OP1F_LFO_MORE_EFFECT) == 0 && op1f_more_lfo_get(2) == OP1F_LFO_MORE_EFFECT);
    before = fits_calls;
    CHECK(op1f_lfo_more_set(&card, 2, 0) == 0 && op1f_more_lfo_get(2) == 0 && fits_calls == before);
    CHECK(op1f_more_lfo_set(2, OP1F_LFO_MORE_EFFECT + 1) == 0 && op1f_more_lfo_set(2, 0) == 0 && fits_calls == before);   // the base's own set: not asked
    mock_lfo_more_fits_now = 0;
    op1f_more_frame();
    CHECK(masks_open == 0);

    if (failures == 0) printf("more host test: ok\n");
    return failures ? 1 : 0;
}
