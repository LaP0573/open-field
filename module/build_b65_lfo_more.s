/* Base 65: the unit's own LFO reaches more values. The entries at five functions of the firmware (OS 1.7.3+0); the
 * logic is in module/build_b65_lfo_more.cpp. The base's table puts a JUMP.a to each entry over the first eight bytes of
 * its function, with a trampoline the loader makes in the room named beside it: those eight bytes copied from the
 * running firmware (whole instructions, none relative to its own place, no branch of the firmware lands inside them),
 * and a jump back behind them. A jump to the room is the firmware's function as it always was; a call of the room is
 * the same function returning to its caller.
 *
 *   op1f_lfo_value_entry     the apply of an LFO of the value kind, 0x8d50d4c8
 *   op1f_lfo_element_entry   the apply of the element kind, 0x8d50ba70
 *   op1f_lfo_velocity_entry  the apply of the velocity kind, 0x8d50e0d4
 *   op1f_lfo_random_entry    the apply of the random kind, 0x8d50cd80
 *                            Each: R0 the LFO object, R1 the slot's block of eight LFO words, R2 the class (the stage
 *                            that applies: module/build_b65_lfo_more.h); the answer in R0. The entry hands its kind
 *                            (1, 3, 5, 2), its room and the three to op1f_lfo_more_apply(kind, room, object, block,
 *                            class), which calls the room once and returns its answer. The applies read no word of
 *                            their caller's stack but the twelve bytes of argument space, which the compiled call of
 *                            the room gives them.
 *   op1f_lfo_convert_entry   the converter an apply calls to move one knob word, 0x8d511d24: R0 the move (its low
 *                            half), R1 the row, R2 the word, the mode on the caller's stack. At rest (the gate holds
 *                            0) or for any other word: the room at once, every register and the stack as they came.
 *                            While the gate holds this word's address: the move's low half kept (signed), the call
 *                            marked recorded, the gate emptied, and back to the caller with the word as it stands in
 *                            R0, the word unwritten: the stage then renders or processes the knob's own value on that
 *                            lane, and the base moves the pack's more value instead.
 *
 * The registers. Each entry is a function's first instruction, reached by a call of compiled code (the applies through
 * their objects' tables, the converter from many places): R0 to R2 and the caller's stack words are the function's
 * arguments, and R3, P0 to P2 and ASTAT hold nothing the caller keeps. The converter's entry decides with R3, P0 and CC
 * and touches no stack word before the room: the room's third instruction reads the mode from the stack as the caller
 * left it. On its own way back it uses R3, P0 and P1, which the converter itself changes too, and R0, its answer. An
 * apply's entry pushes RETS, the class and the block (the wrapper's fourth and fifth arguments then stand at [SP + 12]
 * and [SP + 16]) and gives the compiled code its twelve bytes of argument space. The stack an apply's entry takes at its
 * deepest: 24 bytes (RETS, the class, the block and the twelve), below which the wrapper and the apply take their own.
 */
.section .text
.align 2

.global op1f_lfo_value_entry
.type op1f_lfo_value_entry, STT_FUNC
op1f_lfo_value_entry:
    [--SP] = RETS;
    [--SP] = R2;                            /* the class: the wrapper's fifth argument */
    [--SP] = R1;                            /* the block: its fourth */
    SP += -12;
    R2 = R0;                                /* the LFO object */
    R0 = 1 (X);                             /* the kind: value */
    R1.H = op1f_lfo_value_room;
    R1.L = op1f_lfo_value_room;
    CALL op1f_lfo_more_apply;               /* (kind, room, object, block, class): the apply's answer */
    SP += 20;
    RETS = [SP++];
    RTS;
.size op1f_lfo_value_entry, .-op1f_lfo_value_entry

.global op1f_lfo_element_entry
.type op1f_lfo_element_entry, STT_FUNC
op1f_lfo_element_entry:
    [--SP] = RETS;
    [--SP] = R2;
    [--SP] = R1;
    SP += -12;
    R2 = R0;
    R0 = 3 (X);                             /* the kind: element */
    R1.H = op1f_lfo_element_room;
    R1.L = op1f_lfo_element_room;
    CALL op1f_lfo_more_apply;
    SP += 20;
    RETS = [SP++];
    RTS;
.size op1f_lfo_element_entry, .-op1f_lfo_element_entry

.global op1f_lfo_velocity_entry
.type op1f_lfo_velocity_entry, STT_FUNC
op1f_lfo_velocity_entry:
    [--SP] = RETS;
    [--SP] = R2;
    [--SP] = R1;
    SP += -12;
    R2 = R0;
    R0 = 5 (X);                             /* the kind: velocity */
    R1.H = op1f_lfo_velocity_room;
    R1.L = op1f_lfo_velocity_room;
    CALL op1f_lfo_more_apply;
    SP += 20;
    RETS = [SP++];
    RTS;
.size op1f_lfo_velocity_entry, .-op1f_lfo_velocity_entry

.global op1f_lfo_random_entry
.type op1f_lfo_random_entry, STT_FUNC
op1f_lfo_random_entry:
    [--SP] = RETS;
    [--SP] = R2;
    [--SP] = R1;
    SP += -12;
    R2 = R0;
    R0 = 2 (X);                             /* the kind: random */
    R1.H = op1f_lfo_random_room;
    R1.L = op1f_lfo_random_room;
    CALL op1f_lfo_more_apply;
    SP += 20;
    RETS = [SP++];
    RTS;
.size op1f_lfo_random_entry, .-op1f_lfo_random_entry

.global op1f_lfo_convert_entry
.type op1f_lfo_convert_entry, STT_FUNC
op1f_lfo_convert_entry:
    P0.H = op1f_lfo_gate;
    P0.L = op1f_lfo_gate;
    R3 = [P0];                              /* the word the gate waits for, 0 at rest */
    CC = R3 == R2;
    IF CC JUMP .Lconvert_record;
    JUMP.L op1f_lfo_convert_room;           /* the firmware's converter, as it came */
.Lconvert_record:
    R3 = R0.L (X);
    [P0 + 4] = R3;                          /* the move, signed */
    R3 = 1;
    [P0 + 8] = R3;                          /* a call recorded */
    R3 = 0;
    [P0] = R3;                              /* the gate emptied */
    P1 = R2;
    R0 = [P1];                              /* the word as it stands, unwritten */
    RTS;                                    /* to the converter's caller: the entry was jumped to */
.size op1f_lfo_convert_entry, .-op1f_lfo_convert_entry

/* The gate and the trampolines' rooms, in the pack's zeroed data. The gate's three words: the address of the word
 * awaited while armed (0 at rest), the move recorded, 1 when a call was recorded. Each room: the eight bytes it copies,
 * and eight for the jump back. */
.section .bss
.balign 4
.global op1f_lfo_gate
.type op1f_lfo_gate, STT_OBJECT
op1f_lfo_gate:
    .space 12
.size op1f_lfo_gate, .-op1f_lfo_gate
.balign 4
.global op1f_lfo_value_room
.type op1f_lfo_value_room, STT_OBJECT
op1f_lfo_value_room:
    .space 16
.size op1f_lfo_value_room, .-op1f_lfo_value_room
.balign 4
.global op1f_lfo_element_room
.type op1f_lfo_element_room, STT_OBJECT
op1f_lfo_element_room:
    .space 16
.size op1f_lfo_element_room, .-op1f_lfo_element_room
.balign 4
.global op1f_lfo_velocity_room
.type op1f_lfo_velocity_room, STT_OBJECT
op1f_lfo_velocity_room:
    .space 16
.size op1f_lfo_velocity_room, .-op1f_lfo_velocity_room
.balign 4
.global op1f_lfo_random_room
.type op1f_lfo_random_room, STT_OBJECT
op1f_lfo_random_room:
    .space 16
.size op1f_lfo_random_room, .-op1f_lfo_random_room
.balign 4
.global op1f_lfo_convert_room
.type op1f_lfo_convert_room, STT_OBJECT
op1f_lfo_convert_room:
    .space 16
.size op1f_lfo_convert_room, .-op1f_lfo_convert_room
