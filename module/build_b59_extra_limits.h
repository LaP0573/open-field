// Base 59: extra sounds (module/build_b59_extra.cpp). Its numbers stand in this one file.
//
// The guard's budget, room and cut: one extra with three notes takes about 166,000 to 268,000 cycles a block on a
// unit, a single block up to 80,000 more at a note's start; the numbers leave the unit's own sound its block with room
// to spare. The guard's lines in the log give a whole block's time.
#ifndef BUILD_B59_EXTRA_LIMITS_H
#define BUILD_B59_EXTRA_LIMITS_H

enum {
    OP1F_EXTRAS = 4,                    // how many extra sounds at once
    OP1F_EXTRA_LINES = OP1F_EXTRAS + 1, // the delay's and cwo's lines: one spare, so that a build finds a clean line while
                                        // the frame side clears the one just left
    OP1F_EXTRA_BLOCK = 580498,          // a sound block's period on the unit, cycles (64 frames at 44.1 kHz, 400 MHz): a block that takes longer is late
    OP1F_EXTRA_BUDGET = 464000,         // the most a whole sound block may take while extras play (80 % of the period)
    OP1F_EXTRA_ROOM = 60000,            // the room a new note of an extra must find under the budget: all of it for a note that
                                        // starts an extra already built (idle or ringing), and for each note after a build's
                                        // first in its block; the most for one on an extra that sounds
    OP1F_EXTRA_ROOM_LEAST = 8000,       // the least such room: a note on an extra that sounds asks its last render's cost a
                                        // voice sounding, held between this and OP1F_EXTRA_ROOM
    OP1F_EXTRA_ROOM_COST = 1000000,     // the most of a render's cost the room's multiply takes (the product stays in 32 bits)
    OP1F_EXTRA_BUILD_ROOM = 150000,     // the room of a build's first note while its sound has not been built as it is now.
                                        // Build blocks took 80,000, 180,000 and 199,000 on an emulated unit (swap, factory,
                                        // layers, render), two light drums' 101,000 and 114,000. Such a build gets in only
                                        // at load + room taken <= 314,000 (the budget less this): the dearest measured
                                        // (199,000, a sampler) and a key of his own (about 61,000 more in his sound's
                                        // render) then end at 574,000 at most, under the block's 580,498. At 200,000 light
                                        // sounds beside two sounding extras were refused for good, and a refused build
                                        // never measures what it really costs.
    OP1F_EXTRA_CUT = 540000,            // a block that took more than this (93 %): an extra is faded out at once, its voices ended, its build kept
    OP1F_EXTRA_OVER = 8,                // blocks in a row over the budget before the first step (a note's start costs more for a block or two)
    OP1F_EXTRA_PACE = 128,              // blocks between two steps while the load stays over the budget (a power of two)
    OP1F_EXTRA_RING_FLOOR = 15,         // the plain ring's floor, a shift: 2^15, 96 dB under full scale
    OP1F_EXTRA_RING_QUIET = 8,          // the quiet blocks that end a plain ring
    OP1F_EXTRA_RING_BLOCKS = 512,       // a plain ring's longest
    OP1F_EXTRA_FX_FLOOR = 20,           // the floor of a ring with an effect that rings: 2^20, 66 dB under full scale
    OP1F_EXTRA_FX_BLOCKS = 8192,        // such a ring's longest: 11.9 s
    OP1F_EXTRA_QUIET_DELAY = 704,       // the quiet blocks that end a ring, by effect: delay
    OP1F_EXTRA_QUIET_CWO = 3600,        // cwo: 5.2 s, for cwo sends an echo back up to 4.7 s after a note
    OP1F_EXTRA_QUIET_SPRING = 512,      // spring
    OP1F_EXTRA_QUIET_MOTHER = 1100      // mother
};
static_assert((OP1F_EXTRA_PACE & (OP1F_EXTRA_PACE - 1)) == 0, "the pace is a power of two");
static_assert(OP1F_EXTRA_ROOM_LEAST <= OP1F_EXTRA_ROOM && OP1F_EXTRA_ROOM < OP1F_EXTRA_BUDGET, "the room's floor under its most");
static_assert(OP1F_EXTRA_ROOM <= OP1F_EXTRA_BUILD_ROOM && OP1F_EXTRA_BUILD_ROOM <= (OP1F_EXTRA_BUDGET >> 1),
              "a build's room over a note's, under half the budget");

#endif
