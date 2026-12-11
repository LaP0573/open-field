// Base 70: the lost-place unit's names for the base's other units (module/build_b70_lost.cpp). Nothing here is a pack's
// to call. Taken in after one of the base's card headers, which names OP1F_NAMED.
//
// The stages unit (module/build_r5_stages.cpp) and the memory unit (module/build_r5_memory.cpp) tell the unit, on the
// display thread, at the points where they say their lines:
//   op1f_lost_add(slot, pack, why)              an ask of a pack lost its place: `slot` is its card's slot of
//                                               op1f_cards_2, `pack` the card's name (sixteen bytes, zero padded), `why`
//                                               one of the reasons below
//   op1f_lost_hold(slot, pack, cycles, bytes)   an ask of a pack was taken in: a stage's declared cycles a block, as the
//                                               stages unit counts them toward its budget (a stage at the instrument
//                                               twice), or the bytes of a block of working memory given to it
// The reasons:
//   OP1F_LOST_BUDGET      a stage left aside: the stages would take more than 174000 cycles a block
//   OP1F_LOST_TOO_MANY    a stage left aside: it would be the seventeenth
//   OP1F_LOST_MEMORY      a memory ask at the start refused: for room, too large, or the sixty-fifth
//   OP1F_LOST_FORM        a stage or a memory ask left aside for its form: its name, its table, a stage's cost
//   OP1F_LOST_SLOW        a stage switched off until the next start, by either of its two rules
//   OP1F_LOST_ITS_MEMORY  a stage left aside because its memory was refused: the memory unit has said why already, so
//                         this names the pack and says nothing of what ran out

#ifndef OP1F_BUILD_B70_LOST_H
#define OP1F_BUILD_B70_LOST_H

enum { OP1F_LOST_BUDGET = 1, OP1F_LOST_TOO_MANY = 2, OP1F_LOST_MEMORY = 3, OP1F_LOST_FORM = 4, OP1F_LOST_SLOW = 5,
       OP1F_LOST_ITS_MEMORY = 6 };

extern "C" void op1f_lost_add(unsigned slot, const char* pack, unsigned why) OP1F_NAMED("op1f_lost_add");
extern "C" void op1f_lost_hold(unsigned slot, const char* pack, unsigned cycles, unsigned bytes) OP1F_NAMED("op1f_lost_hold");

#endif
