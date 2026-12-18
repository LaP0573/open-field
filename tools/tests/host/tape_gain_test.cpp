// Host test of the base's tape gain (module/build_b56_tape_gain.cpp, base 56): the join's answers and lines, the
// firmware's call made once a block with its pointer as it came, nothing written while nothing is joined or every
// gain is full, the product of several functions in the order they joined, a gain below 0 taken as 0, the tape's
// words multiplied (a solo's 0 stays 0, a word already lowered is lowered further), tracks 5 to 8 offered but never
// written into the tape's words, every function handed eight full words, and op1f_tape_gain's words. Built for a
// 32-bit target (the card header holds four-byte addresses), once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/tape_gain_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_tape_gain.py runs it. VERBOSE=1 prints the base's lines.
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef unsigned int u32;
static int lines, masks_open;
static char last_line[300];
static bool verbose = getenv("VERBOSE") != 0;
extern "C" void op1f_log(int level, const char*, int, const char* format, ...) {
    ++lines;
    va_list a; va_start(a, format); vsnprintf(last_line, sizeof last_line, format, a); va_end(a);
    if (verbose) fprintf(stderr, "[%d] %s\n", level, last_line);
}
extern "C" unsigned op1f_mask() { ++masks_open; return 0x55u; }
extern "C" void op1f_unmask(unsigned was) { if (was == 0x55u) --masks_open; }

extern "C" volatile int mock_tape_words[4];
volatile int mock_tape_words[4];
static int* before_read_word;
static int before_read_calls;
extern "C" void mock_before_read(int* word) { before_read_word = word; ++before_read_calls; }
// Base 71's capture, asked first at the place: a stand-in here (tools/tests/host/tape_capture_test.cpp tests the two together).
static int capture = -1;
extern "C" int op1f_tape_capture_block(void) { return capture; }

#include "../../../module/build_b56_tape_gain.cpp"

static int failures;
#define CHECK(c) do { if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static const int F = 0x7fffffff, HALF = 0x40000000, QUARTER = 0x20000000;
static Op1fCard card(const char* name) { Op1fCard c; memset(&c, 0, sizeof c); strncpy(c.name, name, 16); return c; }
static int exact(int a, int b) { return (int)(((long long)a * (long long)b) >> 31); }

// A block as the driver makes it: the tape's words set (full, or 0 for a track soloed out), then the place's call.
static int driver_word;
static void block(int w1 = F, int w2 = F, int w3 = F, int w4 = F) {
    mock_tape_words[0] = w1; mock_tape_words[1] = w2; mock_tape_words[2] = w3; mock_tape_words[3] = w4;
    op1f_tape_gain_place(&driver_word);
}
static bool words(int w1, int w2, int w3, int w4) {
    return mock_tape_words[0] == w1 && mock_tape_words[1] == w2 && mock_tape_words[2] == w3 && mock_tape_words[3] == w4;
}

// The packs' functions.
static int all_full_seen;                                    // every call handed eight full words
static void check_full(int* g) { for (int t = 0; t < 8; ++t) if (g[t] != F) all_full_seen = 0; }
static int saw_solo;
static void track1_half(int* g) {
    saw_solo = words(F, 0, 0, 0);                    // packs reading the unit's solo before lowering it
    check_full(g);
    g[0] = HALF;
}
static void track1_quarter_track6_half(int* g) { check_full(g); g[0] = QUARTER; g[5] = HALF; }
static void track2_below_zero(int* g) { check_full(g); g[1] = -5; }
static void nothing(int* g) { check_full(g); }
static void all_to(int* g, int v) { for (int t = 0; t < 8; ++t) g[t] = v; }
static void eighth_everywhere(int* g) { check_full(g); all_to(g, 0x10000000); }
static void f1(int* g) { nothing(g); } static void f2(int* g) { nothing(g); } static void f3(int* g) { nothing(g); }
static void f4(int* g) { nothing(g); } static void f5(int* g) { nothing(g); } static void f6(int* g) { nothing(g); }
static void f7(int* g) { nothing(g); } static void f8(int* g) { nothing(g); }

static void tap(u32 key, u32 ms, u32 length = 50, int plain = 1, int passed = 1) {
    op1f_tape_tap(key, 1, plain, ms);
    op1f_tape_tap(key, 0, passed, ms + length);
}

static u32 selected;
extern "C" int op1f_tape_now(Op1fTapeNow* now) {
    CHECK(now->bytes == sizeof *now);
    now->track = selected;
    return 0;
}

static Op1fTapeGainFn extra;
static int joins, full_list;
static int join_extra(Op1fTapeGainFn fn) {
    CHECK(masks_open == 0);
    ++joins;
    if (full_list) return 0;
    extra = fn;
    return 1;
}

// 8 tracks calls its list after the base's place. The join must only mask the extra four
// tracks, without applying a pack's gains again. Here a base gain halves track 6.
static void check_extra(int track) {
    int g[8];
    all_to(g, F);
    CHECK(extra != 0);
    if (extra) extra(g);
    for (int t = 0; t < 8; ++t)
        CHECK(g[t] == (!track || t < 4 || t + 1 == track ? F : 0));
}

static void eight_test() {
    op1f_track_gain_join = join_extra;
    const u32 tape = 4, t2 = 7;
    op1f_tape_tap(tape, 1, 0, 0);
    selected = 1;                                    // press refused: no eight-track cache
    tap(t2, 20); tap(t2, 140);
    CHECK(!joins && !op1f_tape_latch_frame(1));
    selected = 5;
    full_list = 1;
    tap(t2, 400); tap(t2, 520);
    CHECK(joins == 1 && !op1f_tape_latch_frame(1));
    full_list = 0;
    tap(t2, 700); tap(t2, 840);
    op1f_tape_tap(tape, 0, 0, 920);
    CHECK(joins == 2 && op1f_tape_latch_frame(1) == 6);
    block();
    CHECK(words(0, 0, 0, 0) && op1f_tape_gain()[5] == HALF);
    check_extra(6);
    block(0, 0, 0, 0);                               // held extra track has priority
    check_extra(0);
    capture = 2;
    block();
    CHECK(words(0, 0, F, 0));
    check_extra(0);
    capture = -1;
    block();
    tap(t2, 1000); tap(t2, 1120);                    // switch banks between audio callbacks
    CHECK(op1f_tape_latch_frame(1) == 2);
    check_extra(6);
    block();
    check_extra(2);
    op1f_tape_tap(tape, 1, 0, 1300);
    selected = 7;
    tap(9, 1320); tap(9, 1440);
    CHECK(op1f_tape_latch_frame(1) == 8);
    block();
    check_extra(8);
    tap(9, 1700); tap(9, 1820);
    op1f_tape_tap(tape, 0, 0, 1900);
    CHECK(!op1f_tape_latch_frame(1) && joins == 2);
    block();
    check_extra(0);
}

static void solo_test() {
    const volatile int* gains = op1f_tape_gain();
    const u32 t1 = 6, t2 = 7, t3 = 8, t4 = 9;
    tap(t2, 0);
    CHECK(op1f_tape_latch_frame(1) == 0);
    tap(t2, 140);
    CHECK(op1f_tape_latch_frame(1) == 2);
    block();
    CHECK(words(0, F, 0, 0) && gains[1] == F && gains[7] == 0);
    block(F, 0, F, 0);                               // held T1 + T3 win, even with no gain function joined
    CHECK(words(F, 0, F, 0) && gains[7] == F);
    capture = 3;
    block();
    CHECK(words(0, 0, 0, F) && gains[3] == F);
    capture = -1;
    block();
    CHECK(words(0, F, 0, 0));
    tap(t4, 400); tap(t4, 550);                      // switch, then toggle off
    block();
    CHECK(words(0, 0, 0, F));
    tap(t4, 800); tap(t4, 960);
    block();
    CHECK(words(F, F, F, F));
    for (int i = 0; i < 8; ++i) CHECK(gains[i] == F);

    tap(t1, 1200); tap(t2, 1300);                    // different tracks
    CHECK(op1f_tape_latch_frame(1) == 0);
    tap(t2, 1700); tap(t2, 1800, 300);               // late pair, then a hold
    CHECK(op1f_tape_latch_frame(1) == 0);
    tap(t2, 2150); tap(t2, 2250, 50, 0);             // shifted or outside Tape
    CHECK(op1f_tape_latch_frame(1) == 0);
    tap(t2, 2350); tap(t2, 2450, 50, 1, 0);          // taken by a pack
    CHECK(op1f_tape_latch_frame(1) == 0);
    tap(t2, 2550); tap(0, 2610); tap(t2, 2680);      // a turn intervened
    CHECK(op1f_tape_latch_frame(1) == 0);
    op1f_tape_tap(4, 1, 0, 2750);                    // Tape + track keys belong to 8 tracks
    tap(t2, 2800); tap(t2, 2920);
    op1f_tape_tap(4, 0, 0, 3000);
    CHECK(op1f_tape_latch_frame(1) == 0);
    op1f_tape_tap(t1, 1, 1, 3100);
    tap(t3, 3120); tap(t3, 3200);                    // overlapping track keys
    op1f_tape_tap(t1, 0, 1, 3260);
    CHECK(op1f_tape_latch_frame(1) == 0);
    tap(t1, 3400);
    CHECK(op1f_tape_latch_frame(0) == 0);            // leaving cancels even a single tap
    tap(t1, 3500);
    CHECK(op1f_tape_latch_frame(1) == 0);
    tap(t3, 0xffffff90u); tap(t3, 30);               // two taps across clock wrap
    CHECK(op1f_tape_latch_frame(1) == 3);
    CHECK(op1f_tape_latch_frame(0) == 0);
    block();
    CHECK(words(F, F, F, F) && masks_open == 0);
}

int main() {
    Op1fCard a = card("tape automation"), b = card("duck"), sixteen = card("sixteen letters!");

    // Nothing joined: the firmware's call made with the driver's pointer, the words as the driver left them.
    block(F, 0, F, F);
    CHECK(before_read_calls == 1 && before_read_word == &driver_word);
    CHECK(words(F, 0, F, F));
    CHECK(op1f_tape_gain_blocks == 1 && op1f_tape_gain_lowered == 0);
    const volatile int* product = op1f_tape_gain();
    CHECK(product != 0 && product == op1f_tape_gain());
    for (int t = 0; t < 8; ++t) CHECK(product[t] == F);

    solo_test();
    int calls = before_read_calls;
    u32 lowered = op1f_tape_gain_lowered;

    // The join: refusals, a first join with its line, a second with the same function (no place, no line).
    lines = 0;
    CHECK(op1f_tape_gain_join(0, track1_half) == 0);
    CHECK(op1f_tape_gain_join(&a, 0) == 0);
    CHECK(op1f_tape_gain_refused == 2 && op1f_tape_gain_joins == 0 && lines == 0);
    CHECK(op1f_tape_gain_join(&a, track1_half) == 1);
    CHECK(op1f_tape_gain_joins == 1 && lines == 1);
    CHECK(strcmp(last_line, "tape gain: 'tape automation' joined (1 of 8)") == 0);
    CHECK(op1f_tape_gain_join(&a, track1_half) == 1);
    CHECK(op1f_tape_gain_joins == 1 && lines == 1 && masks_open == 0);

    // One function: track 1 to half, the others as the driver left them; a soloed-out track stays 0.
    all_full_seen = 1;
    block();
    CHECK(words(HALF, F, F, F));
    CHECK(product[0] == HALF && product[1] == F && product[7] == F);
    block(0, F, F, F);
    CHECK(words(0, F, F, F));
    CHECK(before_read_calls == calls + 2 && op1f_tape_gain_lowered == lowered + 2);

    // Two functions: multiplied in the order they joined; a gain below 0 is 0; tracks 5 to 8 never in the tape's words.
    CHECK(op1f_tape_gain_join(&b, track1_quarter_track6_half) == 1);
    CHECK(op1f_tape_gain_join(&b, track2_below_zero) == 1);
    CHECK(op1f_tape_gain_joins == 3);
    block();
    CHECK(words(exact(HALF, QUARTER), 0, F, F));
    CHECK(product[0] == exact(HALF, QUARTER) && product[1] == 0 && product[5] == HALF && product[4] == F);
    // A word already lowered (by whatever lowers it before this place) is lowered further, not replaced.
    block(HALF, F, F, F);
    CHECK(mock_tape_words[0] == exact(HALF, exact(HALF, QUARTER)));
    CHECK(all_full_seen == 1);

    // The list holds eight: the fourth to the eighth taken, the ninth refused with its line; the joined ones still run.
    CHECK(op1f_tape_gain_join(&a, f1) == 1 && op1f_tape_gain_join(&a, f2) == 1 && op1f_tape_gain_join(&a, f3) == 1);
    CHECK(op1f_tape_gain_join(&a, f4) == 1 && op1f_tape_gain_join(&a, f5) == 1);
    CHECK(op1f_tape_gain_joins == 8);
    int refused = op1f_tape_gain_refused;
    lines = 0;
    CHECK(op1f_tape_gain_join(&sixteen, f6) == 0);
    CHECK(op1f_tape_gain_refused == (u32)refused + 1 && op1f_tape_gain_joins == 8 && lines == 1);
    CHECK(strcmp(last_line, "tape gain: 'sixteen letters!' not joined: the list is full (8)") == 0);
    CHECK(op1f_tape_gain_join(&a, track1_half) == 1 && lines == 1);   // already on the list: taken, no line
    (void)f7; (void)f8; (void)eighth_everywhere;
    block();
    CHECK(words(exact(HALF, QUARTER), 0, F, F));
    CHECK(masks_open == 0 && all_full_seen == 1);

    tap(6, 4000); tap(6, 4150);
    block();
    CHECK(saw_solo && words(exact(HALF, QUARTER), 0, 0, 0) && product[5] == 0);
    op1f_tape_latch_frame(0);
    block();
    CHECK(words(exact(HALF, QUARTER), 0, F, F) && product[5] == HALF);

    eight_test();
    printf("tape gain host test: %s (%d failures)\n", failures ? "FAILED" : "ok", failures);
    return failures ? 1 : 0;
}
