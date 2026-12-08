/* Base 63: the entry at one function of the firmware for a drum engine that sounds (OS 1.7.3+0). The logic is in the
 * drum voices unit (module/build_b63_drum_voices.cpp). The base's table puts a JUMP.a to the entry over the first eight
 * bytes of the function, with a trampoline the loader makes in the room named beside it: those eight bytes copied from
 * the running firmware (whole instructions, none relative to its own place), and a jump back behind them. A jump to
 * the room is the firmware's function as it always was; a call of the room is the same function returning to its
 * caller.
 *
 *   op1f_drum_factory_entry  the drum's voice factory, 0x8f01150c; R0 the drum type, R1 where the eight voice objects
 *                            go, R2 the drum slot whose sample the drum sampler's voices play. With no drum engine that
 *                            sounds (op1f_drum_voices_awake 0), the room at once. Else the entry calls the room, so that
 *                            the firmware's factory builds and returns here, then calls op1f_drum_voices_built(type,
 *                            where, slot) and returns to the factory's caller. The factory answers nothing its callers
 *                            read, and reads no word of its caller's stack (its four callers and its two arms read), so
 *                            the call from here, with the entry's own words above it, builds as the caller's call would.
 *
 * The registers, as at the synth's factory (module/build_r6_engines.s, E1): the entry is a function's first
 * instruction, reached by a call of compiled code (two callers in the audio block's code, two in the key thread's and
 * the start's): R0 to R2 are the function's arguments, and R3, P0 to P2 and ASTAT hold nothing the caller keeps. So the
 * entry decides with R3, P0 and CC, and calls nothing before it has decided; on the way at rest it leaves every other
 * register, RETS, SP and the caller's stack as they came. On the way through the base's function it pushes what it
 * gives back and gives the compiled code its twelve bytes of argument space. The stack it takes at its deepest: 0 bytes
 * at rest, 28 on the way through (RETS, the type, the place, the slot, and the twelve bytes), below which the factory
 * takes its own.
 */
.section .text
.align 2

.global op1f_drum_factory_entry
.type op1f_drum_factory_entry, STT_FUNC
op1f_drum_factory_entry:
    P0.H = op1f_drum_voices_awake;
    P0.L = op1f_drum_voices_awake;
    R3 = [P0];
    CC = R3 == 0;
    IF !CC JUMP .Lfactory_awake;
    JUMP.L op1f_drum_factory_room;          /* at rest: the firmware's own way at once */
.Lfactory_awake:
    [--SP] = RETS;
    [--SP] = R0;                            /* the type */
    [--SP] = R1;                            /* where the eight objects go */
    [--SP] = R2;                            /* the slot */
    SP += -12;
    CALL op1f_drum_factory_room;            /* the firmware's factory, R0 to R2 as they came: it returns here */
    SP += 12;
    R2 = [SP++];                            /* the slot */
    R1 = [SP++];                            /* where */
    R0 = [SP++];                            /* the type */
    SP += -12;
    CALL op1f_drum_voices_built;            /* (type, where, slot) */
    SP += 12;
    RETS = [SP++];
    RTS;
.size op1f_drum_factory_entry, .-op1f_drum_factory_entry

/* The trampoline's room, in the pack's zeroed data: the eight bytes it copies, and eight for the jump back. */
.section .bss
.balign 4
.global op1f_drum_factory_room
.type op1f_drum_factory_room, STT_OBJECT
op1f_drum_factory_room:
    .space 16
.size op1f_drum_factory_room, .-op1f_drum_factory_room
