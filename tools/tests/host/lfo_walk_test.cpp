// Host test of base 65's LFO page side (module/build_b65_lfo_walk.cpp): the red knob's walk into the more values (its
// start only at the parameter's end with more values, its steps at STEP_EIGHT and STEP_FOUR turn units, its stop at the
// last, the way back and the drop past more 0), the red tap's order on the value and random kinds over targets of
// eight and four parameters (and the tap handed on at the last more value), the name for the engine's kind and the
// effect's, the frame's drop at the second frame in a row only (through the more unit's compare and clear), the fit now
// for the pack's set (fits, past the count, another destination, kind or lane), and nothing taken on another screen,
// under shift or on knobs 0 to 2. The firmware's words are a fake memory (OP1F_LFO_RD32, OP1F_LFO_RD8), the more
// values unit's calls stand-ins. Built for a 32-bit target, once, and run once for every case:
// tools/tests/test_lfo_walk.py, with emscripten and node,
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/lfo_walk_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86.
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#define __attribute__(x)
#endif
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int failures;
#define CHECK(c) do { if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

// ---- the firmware's words, as the header names them

static unsigned kinds[16], blocks[16][8], engines[16], effects[16], screen, mode, shown[2];
static unsigned char eight_engine[16], eight_effect[16], rows[6 * 48];
static int strays;

static unsigned fake_rd32(unsigned a) {
    if (a >= 0x119035a0u && a < 0x119035a0u + 64u) return kinds[(a - 0x119035a0u) >> 2];
    if (a >= 0x119037e0u && a < 0x119037e0u + 256u) return blocks[(a - 0x119037e0u) >> 5][((a - 0x119037e0u) & 31u) >> 2];
    if (a >= 0x11903ae0u && a < 0x11903ae0u + 256u) return blocks[8 + ((a - 0x11903ae0u) >> 5)][((a - 0x11903ae0u) & 31u) >> 2];
    if (a >= 0x11904714u && a < 0x11904714u + 64u) return engines[(a - 0x11904714u) >> 2];
    if (a >= 0x11904794u && a < 0x11904794u + 64u) return effects[(a - 0x11904794u) >> 2];
    if (a == 0x848d2540u) return screen;
    if (a == 0x8400f978u) return mode;
    if (a == 0x11904704u) return shown[0];
    if (a == 0x11904708u) return shown[1];
    ++strays;
    printf("stray word read at 0x%08x\n", a);
    return 0;
}
static unsigned fake_rd8(unsigned a) {
    if (a >= 0x840ae3e4u && a < 0x840ae3e4u + 16u) return eight_engine[a - 0x840ae3e4u];
    if (a >= 0x840ae3d0u && a < 0x840ae3d0u + 16u) return eight_effect[a - 0x840ae3d0u];
    if (a >= 0x840af940u && a < 0x840af940u + sizeof rows) return rows[a - 0x840af940u];
    ++strays;
    printf("stray byte read at 0x%08x\n", a);
    return 0;
}
#define OP1F_LFO_RD32(a) fake_rd32((unsigned)(a))
#define OP1F_LFO_RD8(a) fake_rd8((unsigned)(a))

#include "build_b65_lfo_more.h"

// ---- the logger, shift, and the more values unit's calls

static int lines;
extern "C" void op1f_log(int, const char*, int, const char* format, ...) {
    ++lines;
    if (getenv("VERBOSE")) {
        va_list a;
        va_start(a, format);
        vfprintf(stderr, format, a);
        va_end(a);
        fputc('\n', stderr);
    }
}

static int mock_lfo_shift;

static unsigned choices[16], counts[16][2];
static const Op1fParam* tables[16][2];
static int sets;
extern "C" unsigned op1f_more_lfo_get(unsigned place) { return place < 16u ? choices[place] : 0u; }
extern "C" int op1f_more_lfo_set(unsigned place, unsigned choice) {
    ++sets;
    if (place >= 16u || choice > (unsigned)OP1F_LFO_MORE_LAST) return OP1F_BAD_VALUE;
    if (choice != 0) {
        unsigned which = choice >= (unsigned)OP1F_LFO_MORE_EFFECT ? 1u : 0u;
        if (choice - (which ? (unsigned)OP1F_LFO_MORE_EFFECT : (unsigned)OP1F_LFO_MORE_ENGINE) >= counts[place][which]) return OP1F_BAD_VALUE;
    }
    choices[place] = choice;
    return 0;
}
extern "C" unsigned op1f_more_lfo_count(unsigned place, unsigned which, const Op1fParam** values) {
    if (place >= 16u || which > 1u) return 0;
    if (values) *values = counts[place][which] ? tables[place][which] : 0;
    return counts[place][which];
}
static int drops;
extern "C" int op1f_more_lfo_drop(unsigned place, unsigned choice) {
    ++drops;
    if (place >= 16u || choice == 0 || choices[place] != choice) return 0;     // compared and cleared
    choices[place] = 0;
    return 1;
}

#include "../../../module/build_b65_lfo_walk.cpp"

// ---- the scenes

static const Op1fParam BLOOM[3] = {{"bloom", 0, 100, 10}, {"drift", -5, 5, 0}, {"glow", 0, 1000, 500}};
static const Op1fParam GRIT[2] = {{"grit", 1, 16, 8}, {"tilt", 0, 10, 5}};

enum { VALUE = 1, RANDOM = 2, ELEMENT = 3, MIDI = 4, VELOCITY = 5, DSYNTH = 12, SAMPLER = 9, FOUR_FX = 3 };
static const unsigned AT_HIGH = 15360u << 16, BELOW_HIGH = 14336u << 16, LANE_6 = 13312u << 16;
static const unsigned RANDOM_7 = 0x5e50d792u, RANDOM_6 = 0x50d79434u, RANDOM_5 = 0x435e50d6u, RANDOM_ALL = 0x6bca1af0u;

static void row(unsigned kind, unsigned low, unsigned high, unsigned speed) {
    unsigned char* r = &rows[48 * kind + 18];
    r[0] = (unsigned char)low; r[1] = (unsigned char)(low >> 8);
    r[2] = (unsigned char)high; r[3] = (unsigned char)(high >> 8);
    r[4] = (unsigned char)speed; r[5] = (unsigned char)(speed >> 8);
}

static void reset() {
    memset(kinds, 0, sizeof kinds);
    memset(blocks, 0, sizeof blocks);
    memset(choices, 0, sizeof choices);
    memset(counts, 0, sizeof counts);
    memset(&walk, 0, sizeof walk);
    memset(misses, 0, sizeof misses);
    for (unsigned p = 0; p < 16; ++p) {
        engines[p] = p < 8 ? DSYNTH : SAMPLER;
        effects[p] = FOUR_FX;
        tables[p][0] = BLOOM;
        tables[p][1] = GRIT;
    }
    mock_lfo_shift = 0;
    sets = 0;
}

// The LFO page of `place` shown, its kind `kind`, its destination the engine (`effect` 0) or the effect.
static void show(unsigned place, unsigned kind, int effect) {
    mode = place >= 8 ? 1u : 0u;
    shown[mode] = place & 7u;
    kinds[place] = kind;
    screen = 31u + kind;
    unsigned dest = effect ? 2u : 0u;
    blocks[place][2] = kind == VALUE ? (dest << 28) | (1024u << 16) : (dest << 27) | (1024u << 16);
}

static int turn(int knob, int units) { return op1f_lfo_more_turn(knob, units); }
static int tap(int shifted = 0) {
    unsigned record[4] = {0x39u, 0, 0, 0};
    return op1f_lfo_more_down(record, shifted);
}

int main() {
    eight_engine[DSYNTH] = 1;
    eight_engine[SAMPLER] = 1;
    row(VALUE, 1024, 15360, 15360);
    row(ELEMENT, 1024, 15360, 15360);
    row(VELOCITY, 1024, 15360, 15360);

    // The walk's start: only a turn up, at the parameter's end, with more values.
    reset();
    show(0, VALUE, 0);
    counts[0][0] = 3;
    blocks[0][3] = BELOW_HIGH;                                                    // the last lane, short of the end: stock's turn
    CHECK(turn(3, 1024) == 0 && choices[0] == 0);
    blocks[0][3] = AT_HIGH;
    CHECK(turn(3, -1024) == 0 && choices[0] == 0);                                // down at the end: stock's
    counts[0][0] = 0;
    CHECK(turn(3, 1024) == 0 && choices[0] == 0);                                 // no more values
    counts[0][0] = 3;
    CHECK(turn(3, 1) == 1 && choices[0] == 1);                                    // the first unit past the end: more 0

    // Its steps: one every 4369 units on eight parameters, a stop at the last, the way back and the drop.
    CHECK(turn(3, 4368) == 1 && choices[0] == 1);
    CHECK(turn(3, 1) == 1 && choices[0] == 2);
    CHECK(turn(3, 4368) == 1 && choices[0] == 2);
    CHECK(turn(3, 1) == 1 && choices[0] == 3);                                    // the last of three
    CHECK(turn(3, 100000) == 1 && choices[0] == 3);                               // held at the last, at its middle
    CHECK(turn(3, -2184) == 1 && choices[0] == 3);
    CHECK(turn(3, -1) == 1 && choices[0] == 2);
    CHECK(turn(3, -4369) == 1 && choices[0] == 1);
    CHECK(turn(3, -4368) == 1 && choices[0] == 1);
    CHECK(turn(3, -1) == 1 && choices[0] == 0 && blocks[0][3] == AT_HIGH);       // past more 0: dropped, the word as it was
    CHECK(turn(3, -1024) == 0);                                                   // no longer walked: stock's
    CHECK(turn(3, 1024) == 1 && choices[0] == 1);                                 // a detent in, a detent out
    CHECK(turn(3, -1024) == 1 && choices[0] == 0);
    CHECK(turn(3, 6000) == 1 && choices[0] == 2);                                 // a fast turn: past more 0 at once
    CHECK(turn(3, 0) == 1 && choices[0] == 2);                                    // walked: taken, nothing moves

    // A choice set by the tap is walked from its middle.
    choices[0] = 1;
    walk.choice[0] = 0;
    CHECK(turn(3, 2184) == 1 && choices[0] == 1);
    CHECK(turn(3, 1) == 1 && choices[0] == 2);

    // Four parameters (an effect): one every 8738 units; element and velocity as value; a drum place.
    reset();
    show(1, ELEMENT, 1);
    counts[1][1] = 2;
    blocks[1][3] = AT_HIGH;
    CHECK(turn(3, 1) == 1 && choices[1] == 65);
    CHECK(turn(3, 8737) == 1 && choices[1] == 65);
    CHECK(turn(3, 1) == 1 && choices[1] == 66);
    CHECK(turn(3, 100000) == 1 && choices[1] == 66);                              // held at the last's middle, 4369
    CHECK(turn(3, -4369) == 1 && choices[1] == 66);
    CHECK(turn(3, -1) == 1 && choices[1] == 65);
    reset();
    show(10, VELOCITY, 0);
    counts[10][0] = 1;
    blocks[10][3] = AT_HIGH;
    CHECK(turn(3, 1024) == 1 && choices[10] == 1 && choices[2] == 0);
    CHECK(turn(3, 5000) == 1 && choices[10] == 1);                                // one more value: held at its middle, 2184
    CHECK(turn(3, -2184) == 1 && choices[10] == 1);
    CHECK(turn(3, -1) == 1 && choices[10] == 0);

    // The random kind has no walk; an LFO aimed elsewhere has none.
    reset();
    show(0, RANDOM, 0);
    counts[0][0] = 3;
    blocks[0][3] = AT_HIGH;
    blocks[0][7] = RANDOM_7;
    CHECK(turn(3, 1024) == 0 && choices[0] == 0);
    show(0, VALUE, 0);
    blocks[0][2] = (1u << 28) | (1024u << 16);                                    // the envelope
    CHECK(turn(3, 1024) == 0 && tap() == 0 && choices[0] == 0);

    // Nothing taken on another screen, under shift, or on knobs 0 to 2.
    reset();
    show(0, VALUE, 0);
    counts[0][0] = 3;
    blocks[0][3] = AT_HIGH;
    for (int k = 0; k < 3; ++k) CHECK(turn(k, 1024) == 0);
    mock_lfo_shift = 1;
    CHECK(turn(3, 1024) == 0 && tap() == 0);
    mock_lfo_shift = 0;
    CHECK(tap(1) == 0);
    screen = 31;                                                                  // tremolo's page
    CHECK(turn(3, 1024) == 0 && tap() == 0);
    screen = 35;                                                                  // midi's
    CHECK(turn(3, 1024) == 0 && tap() == 0);
    screen = 77;                                                                  // a pack's page, or the base's own
    CHECK(turn(3, 1024) == 0 && tap() == 0);
    screen = 34;                                                                  // element's page, the slot's kind value
    CHECK(turn(3, 1024) == 0 && tap() == 0);
    screen = 32;
    mode = 2;                                                                     // the tape
    CHECK(turn(3, 1024) == 0 && tap() == 0);
    mode = 0;
    CHECK(choices[0] == 0 && sets == 0);
    choices[0] = 2;                                                               // a choice that fits, another screen: no knob, no tap
    screen = 33;
    CHECK(turn(3, -1024) == 0 && tap() == 0 && choices[0] == 2);
    screen = 32;
    CHECK(turn(0, -100000) == 0 && choices[0] == 2);
    unsigned other[1] = {0x38u};
    CHECK(op1f_lfo_more_down(other, 0) == 0 && op1f_lfo_more_up(0x38) == 0);
    CHECK(op1f_lfo_more_down(0, 0) == 0);

    // The tap on value, eight parameters: last lane, more 0, 1, 2, then handed on; its up taken with a taken down.
    reset();
    show(0, VALUE, 0);
    counts[0][0] = 3;
    blocks[0][3] = LANE_6;
    CHECK(tap() == 0 && op1f_lfo_more_up(0x39) == 0 && choices[0] == 0);         // not the last lane: stock's
    blocks[0][3] = BELOW_HIGH;                                                    // lane 7, short of the end
    CHECK(tap() == 1 && choices[0] == 1 && op1f_lfo_more_up(0x39) == 1 && op1f_lfo_more_up(0x39) == 0);
    CHECK(tap() == 1 && choices[0] == 2 && op1f_lfo_more_up(0x39) == 1);
    CHECK(tap() == 1 && choices[0] == 3 && op1f_lfo_more_up(0x39) == 1);
    CHECK(tap() == 0 && choices[0] == 0 && op1f_lfo_more_up(0x39) == 0);         // the last: dropped, stock's next step
    counts[0][0] = 0;
    CHECK(tap() == 0 && choices[0] == 0);                                         // no more values

    // Value, four parameters (an effect): lane 3 at the end.
    reset();
    show(3, VALUE, 1);
    counts[3][1] = 2;
    blocks[3][3] = LANE_6;                                                        // lane 3 too on four
    CHECK(tap() == 1 && choices[3] == 65 && op1f_lfo_more_up(0x39) == 1);
    CHECK(tap() == 1 && choices[3] == 66 && op1f_lfo_more_up(0x39) == 1);
    CHECK(tap() == 0 && choices[3] == 0);
    blocks[3][3] = 10240u << 16;                                                  // lane 2
    CHECK(tap() == 0 && choices[3] == 0);

    // Random, eight parameters: n 7 alone is the last single lane.
    reset();
    show(0, RANDOM, 0);
    counts[0][0] = 2;
    blocks[0][7] = RANDOM_6;
    CHECK(tap() == 0 && choices[0] == 0);
    blocks[0][7] = RANDOM_ALL;
    CHECK(tap() == 0 && choices[0] == 0);
    blocks[0][7] = RANDOM_7;
    CHECK(tap() == 1 && choices[0] == 1 && op1f_lfo_more_up(0x39) == 1);
    CHECK(tap() == 1 && choices[0] == 2 && op1f_lfo_more_up(0x39) == 1);
    CHECK(tap() == 0 && choices[0] == 0);                                         // on to "all", stock's

    // Random, four parameters (an effect, a drum place): n 6 or 7 is lane 3.
    reset();
    show(12, RANDOM, 1);
    counts[12][1] = 1;
    blocks[12][7] = RANDOM_5;
    CHECK(tap() == 0 && choices[12] == 0);
    blocks[12][7] = RANDOM_6;
    CHECK(tap() == 1 && choices[12] == 65 && op1f_lfo_more_up(0x39) == 1);
    CHECK(tap() == 0 && choices[12] == 0);
    blocks[12][7] = RANDOM_7;
    CHECK(tap() == 1 && choices[12] == 65 && op1f_lfo_more_up(0x39) == 1);

    // The name: the chosen more value's for its part's kind at the last lane; 0 otherwise.
    reset();
    show(0, VALUE, 0);
    counts[0][0] = 3;
    blocks[0][3] = AT_HIGH;
    CHECK(op1f_lfo_more_name(0, 7) == 0);                                         // no choice
    choices[0] = 2;
    const char* name = op1f_lfo_more_name(0, 7);
    CHECK(name != 0 && !strcmp(name, "drift"));
    CHECK(op1f_lfo_more_name(0, 6) == 0 && op1f_lfo_more_name(2, 7) == 0 && op1f_lfo_more_name(1, 7) == 0 && op1f_lfo_more_name(0, -1) == 0);
    screen = 36;
    CHECK(op1f_lfo_more_name(0, 7) == 0);                                         // not the slot's kind's page
    screen = 32;
    blocks[0][3] = LANE_6;
    CHECK(op1f_lfo_more_name(0, 7) == 0);                                         // no longer fits
    reset();
    show(9, ELEMENT, 1);
    counts[9][1] = 2;
    blocks[9][3] = AT_HIGH;
    choices[9] = 66;
    name = op1f_lfo_more_name(2, 3);
    CHECK(name != 0 && !strcmp(name, "tilt"));
    name = op1f_lfo_more_name(2, 7);                                              // as it may come before the mask
    CHECK(name != 0 && !strcmp(name, "tilt"));
    CHECK(op1f_lfo_more_name(0, 3) == 0 && op1f_lfo_more_name(2, 2) == 0);
    counts[9][1] = 1;                                                             // the ride shrank under the choice
    CHECK(op1f_lfo_more_name(2, 3) == 0);
    reset();
    show(4, RANDOM, 0);
    counts[4][0] = 1;
    blocks[4][7] = RANDOM_7;
    choices[4] = 1;
    name = op1f_lfo_more_name(0, 7);
    CHECK(name != 0 && !strcmp(name, "bloom"));

    // The frame: a choice that does not fit dropped at the second frame in a row, with a line; one frame's miss kept.
    reset();
    show(0, VALUE, 0);
    counts[0][0] = 3;
    counts[13][1] = 2;
    blocks[0][3] = AT_HIGH;
    kinds[13] = VELOCITY;
    blocks[13][2] = (2u << 27) | (1024u << 16);
    blocks[13][3] = AT_HIGH;
    choices[0] = 2;
    choices[13] = 66;
    int before = lines;
    op1f_lfo_more_frame();
    op1f_lfo_more_frame();
    CHECK(choices[0] == 2 && choices[13] == 66 && lines == before);             // both fit, shown or not
    blocks[0][3] = LANE_6;
    op1f_lfo_more_frame();
    CHECK(choices[0] == 2);
    blocks[0][3] = AT_HIGH;
    op1f_lfo_more_frame();
    blocks[0][3] = LANE_6;
    op1f_lfo_more_frame();
    CHECK(choices[0] == 2 && lines == before);                                    // never two in a row
    op1f_lfo_more_frame();
    CHECK(choices[0] == 0 && choices[13] == 66 && lines == before + 1);
    kinds[13] = MIDI;                                                             // another kind
    op1f_lfo_more_frame();
    CHECK(choices[13] == 66);
    op1f_lfo_more_frame();
    CHECK(choices[13] == 0 && lines == before + 2);
    kinds[13] = VELOCITY;
    choices[13] = 1;                                                              // the engine's, the LFO aimed at the effect
    op1f_lfo_more_frame();
    op1f_lfo_more_frame();
    CHECK(choices[13] == 0 && lines == before + 3 && drops == 3 && sets == 0);       // dropped through the compare and clear alone

    // The fit now, for the pack's set (module/build_b64_more.cpp's op1f_lfo_more_set): the slot's own kind and words,
    // whatever page is shown.
    reset();
    show(5, VALUE, 0);
    screen = 77;
    counts[5][0] = 2;
    counts[5][1] = 2;
    blocks[5][3] = AT_HIGH;
    CHECK(op1f_lfo_more_fits_now(5, OP1F_LFO_MORE_ENGINE + 1) == 1);             // fits
    CHECK(op1f_lfo_more_fits_now(5, OP1F_LFO_MORE_ENGINE + 2) == 0);             // past the ride's count
    CHECK(op1f_lfo_more_fits_now(5, OP1F_LFO_MORE_EFFECT) == 0);                 // another destination: the LFO aims at the engine
    CHECK(op1f_lfo_more_fits_now(5, 0) == 0 && op1f_lfo_more_fits_now(16, OP1F_LFO_MORE_ENGINE) == 0);
    blocks[5][3] = LANE_6;
    CHECK(op1f_lfo_more_fits_now(5, OP1F_LFO_MORE_ENGINE) == 0);                 // not at the last lane
    blocks[5][3] = AT_HIGH;
    kinds[5] = MIDI;
    CHECK(op1f_lfo_more_fits_now(5, OP1F_LFO_MORE_ENGINE) == 0);                 // another kind
    kinds[5] = 0;                                                                 // tremolo
    CHECK(op1f_lfo_more_fits_now(5, OP1F_LFO_MORE_ENGINE) == 0);
    kinds[5] = VALUE;
    blocks[5][2] = (1u << 28) | (1024u << 16);                                    // the envelope
    CHECK(op1f_lfo_more_fits_now(5, OP1F_LFO_MORE_ENGINE) == 0);
    show(14, RANDOM, 1);                                                          // a drum place's random LFO on its effect
    screen = 77;
    counts[14][1] = 1;
    blocks[14][7] = RANDOM_6;
    CHECK(op1f_lfo_more_fits_now(14, OP1F_LFO_MORE_EFFECT) == 1 && op1f_lfo_more_fits_now(14, OP1F_LFO_MORE_ENGINE) == 0);
    blocks[14][7] = RANDOM_ALL;
    CHECK(op1f_lfo_more_fits_now(14, OP1F_LFO_MORE_EFFECT) == 0);                // "all": not the last alone
    CHECK(sets == 0);                                                             // it sets nothing

    CHECK(strays == 0);
    if (failures == 0) printf("lfo walk host test: ok\n");
    return failures ? 1 : 0;
}
