// Base 73: paint under the unit's notices. A pack's card joins a function of its own, and the base calls it once a frame
// after the unit has drawn the screen and before the unit's own popups and notices are drawn over it (the octave, the
// count-in, undo, save, help, the sequencer's notice, the countdown to switch off), on any screen, the unit's own
// included (module/build_r6e_card.h, "Base 73: paint under the unit's notices", says the interface and its rules).
//
// Nothing of the firmware is read or written here. The list and its walk are this unit's; the call itself is the cards
// unit's (module/build_r6d_cards.cpp): op1f_cards_late_call sets what the base keeps for a card's frame function
// (whose call it is, where the display thread's stack stands) around the call, adds its time to the card's frame call,
// and passes by a slot that is not a card with a frame function. The cards unit calls op1f_under_frame once a frame,
// before the frame functions and the popups the render loop handed over, while the paint helpers' canvas is set, with
// the set of the slots whose frame function it calls in this frame; and asks op1f_under_wanted at the frame's end
// whether the next render loop is to hand the unit's popups over (module/build_r6d_popups.s, op1f_under_hold).
//
// The list: a joiner writes the function and its card's slot first and the count after. Nothing is ever taken off the
// list. A walk reads the count once, so a function joined during the walk is called from the next frame on.
//
// Threads: the display thread only, both the join (it logs) and the walk. Compiled for the PC with OP1F_HOST defined,
// by a harness (tools/tests/host/under_test.cpp) that defines the stand-ins named below before it takes this file in.

#include "build_r6e_card.h"
#ifndef OP1F_BUILD_R3_CARD_H
#define OP1F_BUILD_R3_CARD_H                            // so that build_r3_base.h brings what the base's units share and not level 5's words again
#endif
#include "build_r3_base.h"                              // Op1fSlotSet: the slots whose frame function is called

typedef unsigned int u32;

static const char LOG_FILE[] = "../src/main/op1f_under.cpp";
enum { JOINS = OP1F_UNDER_JOINS };

const char op1f_under_1 = 1;                            // the mark: its address is not 0 on base 73 on

// The cards unit's (module/build_r6d_cards.cpp): the slot of a card the base has in use, or -1; and the call of a
// card's function as its frame function is called.
extern "C" int op1f_cards_slot(const Op1fCard* card) OP1F_NAMED("op1f_cards_slot");
extern "C" void op1f_cards_late_call(unsigned slot, Op1fUnderFn fn, const Op1fFrame* now) OP1F_NAMED("op1f_cards_late_call");

static struct {
    Op1fUnderFn fn;
    u32 slot;                                           // the card's slot of op1f_cards_2
} joined[JOINS];                                        // the joined functions, in the order they joined
static u32 joins;                                       // how many: written after the function and its slot
static u32 refused;                                     // joins answered 0
static u32 full_said;                                   // the line of a full list was said
static u32 calls;                                       // under functions called, since the start

extern "C" int op1f_under_join(const Op1fCard* card, Op1fUnderFn fn) {
    if (card == 0 || fn == 0) {
        ++refused;
        return 0;
    }
    int slot = op1f_cards_slot(card);
    if (slot < 0) {                                     // not a card the base serves
        ++refused;
        return 0;
    }
    u32 count = joins;
    for (u32 k = 0; k < count; ++k) {
        if (joined[k].fn == fn && joined[k].slot == (u32)slot) return 1;   // already on the list
    }
    if (count >= (u32)JOINS) {
        ++refused;
        if (!full_said) {
            full_said = 1;
            op1f_log(2, LOG_FILE, 2, "under paint: '%.16s' not joined: the list is full (%u)", card->name, (u32)JOINS);
        }
        return 0;
    }
    joined[count].fn = fn;
    joined[count].slot = (u32)slot;
    joins = count + 1;
    op1f_log(3, LOG_FILE, 1, "under paint: '%.16s' joined (%u of %u)", card->name, count + 1, (u32)JOINS);
    return 1;
}

// From the cards unit's frame work, once a frame, before every card's frame function and the unit's popups: each
// joined function whose card's frame function is called in this frame (`called`), in the order they joined.
extern "C" void op1f_under_frame(const Op1fFrame* now, const Op1fSlotSet* called) OP1F_NAMED("op1f_under_frame");
extern "C" void op1f_under_frame(const Op1fFrame* now, const Op1fSlotSet* called) {
    u32 count = joins;                                  // once: a function joined in this walk waits for the next frame
    if (count == 0 || now == 0 || called == 0) return;
    for (u32 k = 0; k < count; ++k) {
        u32 slot = joined[k].slot;
        if (!op1f_slot_test(called, slot)) continue;    // its card's frame function is not called in this frame
        ++calls;
        op1f_cards_late_call(slot, joined[k].fn, now);
    }
}

// From the cards unit's frame work, at the end of a frame's drawing: 1 when a joined function's card is in `called`
// (the set of the slots whose frame function the base calls), so that the next render loop hands the unit's popups
// over to be drawn after the under functions; else 0.
extern "C" int op1f_under_wanted(const Op1fSlotSet* called) OP1F_NAMED("op1f_under_wanted");
extern "C" int op1f_under_wanted(const Op1fSlotSet* called) {
    u32 count = joins;
    if (count == 0 || called == 0) return 0;
    for (u32 k = 0; k < count; ++k) {
        if (op1f_slot_test(called, joined[k].slot)) return 1;
    }
    return 0;
}
