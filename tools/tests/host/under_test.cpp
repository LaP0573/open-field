// Host test of the base's paint under the unit's notices (module/build_b73_under.cpp, base 73): the join's answers and
// lines (card 0, function 0, a card the base does not serve, a first join, the same join twice, the same function for
// another card, a full list said once), the walk in the order joined (not the slots' order), a card whose frame
// function is not called passed by, the frame's record handed on as it came, nothing called with nothing joined, a
// function joined during a walk called from the next frame on, and the ask for the next loop's hold (wanted) true only
// while a joined function's card is called. The cards unit's side (whose call it is, the time added to the card's
// measure) is a stand-in here that records each call. Built for a 32-bit target (the card header holds four-byte
// addresses), once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/under_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_under.py runs it. VERBOSE=1 prints the base's lines.
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef unsigned int u32;
static int lines;
static char last_line[300];
static bool verbose = getenv("VERBOSE") != 0;
extern "C" void op1f_log(int level, const char*, int, const char* format, ...) {
    ++lines;
    va_list a; va_start(a, format); vsnprintf(last_line, sizeof last_line, format, a); va_end(a);
    if (verbose) fprintf(stderr, "[%d] %s\n", level, last_line);
}

#include "../../../module/build_r6e_card.h"

// The cards unit's stand-ins: the slots of the cards the base serves, and the call, which records whose and what.
static const Op1fCard* served[8];
extern "C" int op1f_cards_slot(const Op1fCard* card) {
    for (int i = 0; i < 8; ++i) if (card != 0 && served[i] == card) return i;
    return -1;
}
static u32 calling;                                         // the slot + 1 whose call runs, as the cards unit keeps it
static u32 called_slots[64], called_count;
static const void* called_fns[64];
static const Op1fFrame* frame_seen;
extern "C" void op1f_cards_late_call(unsigned slot, void (*fn)(const Op1fFrame*), const Op1fFrame* now) {
    if (called_count < 64) { called_slots[called_count] = slot; called_fns[called_count] = (const void*)fn; }
    ++called_count;
    calling = slot + 1u;
    fn(now);
    calling = 0;
}

#include "../../../module/build_b73_under.cpp"

static int failures;
#define CHECK(c) do { if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static Op1fCard card(const char* name) { Op1fCard c; memset(&c, 0, sizeof c); strncpy(c.name, name, 16); return c; }

// The packs' under functions: each says it ran, and under whose call.
static u32 ran_a, ran_b, ran_c, calling_in_a;
static void paint_a(const Op1fFrame* f) { ++ran_a; calling_in_a = calling; frame_seen = f; }
static void paint_b(const Op1fFrame* f) { ++ran_b; (void)f; }
static void paint_c(const Op1fFrame* f) { ++ran_c; (void)f; }
static Op1fCard* joiner_card;
static void joins_c(const Op1fFrame* f) { (void)f; op1f_under_join(joiner_card, paint_c); }   // joins another during the walk
static void f0(const Op1fFrame*) {} static void f1(const Op1fFrame*) {} static void f2(const Op1fFrame*) {}
static void f3(const Op1fFrame*) {} static void f4(const Op1fFrame*) {} static void f5(const Op1fFrame*) {}
static void f6(const Op1fFrame*) {} static void f7(const Op1fFrame*) {} static void f8(const Op1fFrame*) {}
static void f9(const Op1fFrame*) {} static void f10(const Op1fFrame*) {} static void f11(const Op1fFrame*) {}
static void f12(const Op1fFrame*) {}
static void (*const fill[])(const Op1fFrame*) = { f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12 };

static Op1fSlotSet slots(int a, int b = -1, int c = -1) {
    Op1fSlotSet s; op1f_slot_none(&s);
    if (a >= 0) op1f_slot_set(&s, (unsigned)a);
    if (b >= 0) op1f_slot_set(&s, (unsigned)b);
    if (c >= 0) op1f_slot_set(&s, (unsigned)c);
    return s;
}
static void walk(const Op1fFrame* now, Op1fSlotSet set) { called_count = 0; op1f_under_frame(now, &set); }
static int wanted(Op1fSlotSet set) { return op1f_under_wanted(&set); }

int main() {
    Op1fCard themes = card("themes"), automation = card("tape automation"), other = card("sixteen letters!"), stranger = card("not served");
    served[1] = &themes;
    served[3] = &automation;
    served[5] = &other;
    Op1fFrame now; memset(&now, 0, sizeof now); now.bytes = 40; now.frame = 7;

    // The mark, and a walk and an ask with nothing joined.
    CHECK(&op1f_under_1 != 0 && op1f_under_1 == 1);
    walk(&now, slots(1, 3, 5));
    CHECK(called_count == 0);
    CHECK(wanted(slots(1, 3, 5)) == 0);
    CHECK(op1f_under_wanted(0) == 0);

    // The refusals: card 0, function 0, a card the base does not serve; no line, nothing on the list.
    lines = 0;
    CHECK(op1f_under_join(0, paint_a) == 0);
    CHECK(op1f_under_join(&automation, 0) == 0);
    CHECK(op1f_under_join(&stranger, paint_a) == 0);
    CHECK(refused == 3 && joins == 0 && lines == 0);
    CHECK(wanted(slots(1, 3, 5)) == 0);

    // A first join with its line; the same join again: 1, no place, no line.
    CHECK(op1f_under_join(&automation, paint_a) == 1);
    CHECK(joins == 1 && lines == 1);
    CHECK(strcmp(last_line, "under paint: 'tape automation' joined (1 of 16)") == 0);
    CHECK(op1f_under_join(&automation, paint_a) == 1);
    CHECK(joins == 1 && lines == 1 && refused == 3);

    // The ask: only while the joined function's card is called in the frame.
    CHECK(wanted(slots(3)) == 1);
    CHECK(wanted(slots(1, 3)) == 1);
    CHECK(wanted(slots(1, 5)) == 0);
    CHECK(wanted(slots(-1)) == 0);

    // The order joined, not the slots' order: automation (slot 3) first, then themes (slot 1).
    CHECK(op1f_under_join(&themes, paint_b) == 1);
    CHECK(joins == 2 && lines == 2);
    CHECK(strcmp(last_line, "under paint: 'themes' joined (2 of 16)") == 0);
    CHECK(wanted(slots(1)) == 1 && wanted(slots(5)) == 0);
    walk(&now, slots(1, 3));
    CHECK(called_count == 2);
    CHECK(called_slots[0] == 3 && called_fns[0] == (const void*)paint_a);
    CHECK(called_slots[1] == 1 && called_fns[1] == (const void*)paint_b);
    CHECK(ran_a == 1 && ran_b == 1);
    CHECK(calling_in_a == 4u && frame_seen == &now);          // under its card's call, with the frame's own record

    // A card whose frame function is not called in this frame is passed by; the others still run.
    walk(&now, slots(1));
    CHECK(called_count == 1 && called_slots[0] == 1 && ran_a == 1 && ran_b == 2);
    walk(&now, slots(5));
    CHECK(called_count == 0 && ran_a == 1 && ran_b == 2);
    walk(&now, slots(-1));
    CHECK(called_count == 0);
    called_count = 0;
    op1f_under_frame(&now, 0);                                 // no set: nothing called
    op1f_under_frame(0, 0);
    Op1fSlotSet all = slots(1, 3, 5);
    op1f_under_frame(0, &all);                                 // no frame's record: nothing called
    CHECK(called_count == 0);

    // The same function for another card is a place of its own, called under that card.
    CHECK(op1f_under_join(&other, paint_b) == 1);
    CHECK(joins == 3 && lines == 3);
    CHECK(wanted(slots(5)) == 1);
    walk(&now, slots(1, 3, 5));
    CHECK(called_count == 3 && called_slots[2] == 5 && called_fns[2] == (const void*)paint_b && ran_b == 4);

    // A function joined during a walk is called from the next frame on.
    joiner_card = &other;
    CHECK(op1f_under_join(&other, joins_c) == 1);
    CHECK(joins == 4);
    walk(&now, slots(1, 3, 5));
    CHECK(joins == 5 && called_count == 4 && ran_c == 0);
    walk(&now, slots(1, 3, 5));
    CHECK(called_count == 5 && ran_c == 1 && called_fns[4] == (const void*)paint_c);   // joins_c's second join changes nothing
    CHECK(joins == 5);

    // The list holds sixteen: the sixth to the sixteenth taken, the seventeenth refused with its line, the eighteenth
    // refused without one; one already on the list still answers 1; the joined ones still run, in their order.
    int i = 0;
    while (joins < (u32)OP1F_UNDER_JOINS) CHECK(op1f_under_join(&themes, fill[i++]) == 1);
    CHECK(joins == 16 && i == 11);
    u32 was_refused = refused;
    lines = 0;
    CHECK(op1f_under_join(&other, fill[11]) == 0);
    CHECK(refused == was_refused + 1 && joins == 16 && lines == 1);
    CHECK(strcmp(last_line, "under paint: 'sixteen letters!' not joined: the list is full (16)") == 0);
    CHECK(op1f_under_join(&automation, fill[12]) == 0);
    CHECK(refused == was_refused + 2 && lines == 1);
    CHECK(op1f_under_join(&automation, paint_a) == 1 && lines == 1);
    walk(&now, slots(1, 3, 5));
    CHECK(called_count == 16 && called_slots[0] == 3 && called_fns[0] == (const void*)paint_a);
    CHECK(called_fns[15] == (const void*)fill[10] && called_slots[15] == 1);
    walk(&now, slots(3));
    CHECK(called_count == 1 && called_slots[0] == 3);
    CHECK(wanted(slots(3)) == 1 && wanted(slots(-1)) == 0);
    CHECK(calls > 0);

    if (failures) { printf("under paint host test: %d failure(s)\n", failures); return 1; }
    printf("under paint host test: ok\n");
    return 0;
}
