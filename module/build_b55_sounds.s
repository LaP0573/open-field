/* Base 55: sound files, the load side. The stubs for the eight places of module/build_b55_sounds.cpp (profiles/
 * op1f-1.7.3.json, group base; all but KP form "call": a CALL.a over eight bytes, the firmware's own RTS of ours
 * landing behind them; KP a jump). Read in sweeps of the key loop 0x8c0b25a8, of the two list jobs 0x8d4ecb04
 * (synth), 0x8d4ec194 (drum), and of the knob words' read 0x8d514790 with two of its fifteen callers.
 *
 *   K   0x8c0b26f4  the key loop, its queue of events empty: the load of the address of the byte it tests before
 *                   its call of the consumer (that call cannot take eight bytes: a branch lands six bytes into them).
 *                   Every wake passes here before the loop waits. When the byte is set the loop calls 0x8f0091d8
 *                   before the consumer, so the stub does too before ours (the loop's own call after it is then
 *                   made again, as after any pass of the loop); then ours, then the load itself. Compiled code and
 *                   0x8f0091d8 keep the registers the loop holds across it; R0 and P1 it loads anew. -> op1f_sounds_key_stub
 *   FS  0x8d4ece6c  the synth job's call of its apply flag (the slot in R0, the job in P5)
 *   FD  0x8d4ec598  the drum job's call of its apply flag (the same)
 *                   The stub hands the job in R1 and jumps to the C function, which makes the firmware's call itself
 *                   and returns to the job with the job's stack, as the firmware's flag did. -> op1f_sounds_flag_*_at
 *   RS  0x8d4ecf28  the synth job's recording load, with the two moves of its arguments before it (the slot, and
 *                   the job's string of the path on its stack; a third argument in R2). The stub redoes the moves,
 *                   asks the C function for the path (job, the job's path) keeping R0 and R2, then jumps to the
 *                   loader with the job's stack and the RETS of the CALL.a, so that it returns where the job's call
 *                   would have.                                                          -> op1f_sounds_raw_synth_at
 *   RD  0x8d4ec522  the drum job's, with the move of its path argument before it and a load from the job's frame
 *                   behind it. A call this time (the load behind it must be made after it), with its own twelve
 *                   bytes of argument space.                                             -> op1f_sounds_raw_drum_at
 *   CS  0x8d4ecdce  the synth job's copy of the recording into the slot's own file (0x8d4ea984: the slot file's
 *                   string in R0, the source's in R1), with the moves of its arguments before it: the destination
 *                   lies 0x1c below the source on the job's frame. Nothing branches into the eight bytes; after the
 *                   copy the job reads only R4, R5, R7 and P5 (the job). The stub redoes the moves, keeps the
 *                   destination and RETS, asks the C function for the source (job, the job's source, the
 *                   destination), then jumps to the copy with the job's stack and the RETS of the CALL.a; when the C
 *                   function answers 0 (base 58: the recording renamed onto the slot's file), it returns to the job
 *                   behind the eight bytes with no copy (the job reads nothing the copy gives back).
 *                                                                                        -> op1f_sounds_copy_synth_at
 *   CD  0x8d4ec42c  the drum job's, the source in R0 before the moves this time.         -> op1f_sounds_copy_drum_at
 *                   The copy opens its source before its destination and leaves the slot's file alone when it
 *                   cannot read it; it reads the source's string and never frees it, so ours, static, serves.
 *
 *   KP  0x8d514790  the entry of the knob words' read (form "jump", with a room: the loader copies the eight bytes
 *                   under the jump into op1f_sounds_page_room and puts a jump back behind them). R0 is the slot,
 *                   RETS the page's return. The stub asks ours; when ours answers the read's vector, it hands it
 *                   back to the page as the read's answer, else the read goes on from the room with R0 and RETS as
 *                   they came.                                                           -> op1f_sounds_page_entry
 *
 * P1 is the register each stub changes before a jump or call: a called function may change it, and neither the key
 * loop nor the jobs hold anything in it across these places. Plain numbers in the stubs' loads: no constants of .set.
 */
.section .text
.align 2

.global op1f_sounds_key_stub
.type op1f_sounds_key_stub, STT_FUNC
op1f_sounds_key_stub:
    [--SP] = RETS;
    SP += -12;
    P1.H = 0x0802;                          /* the byte the loop tests next: 0x0802bdec */
    P1.L = 0xbdec;
    R0 = B[P1] (Z);
    CC = R0 == 0;
    IF CC JUMP .Lkey_turn;
    P1.H = 0x8f00;                          /* set: the loop's own call 0x8f0091d8 first, as the loop makes it */
    P1.L = 0x91d8;
    CALL (P1);
.Lkey_turn:
    CALL op1f_sounds_key_turn;              /* the consumer, the posts, the applies */
    SP += 12;
    RETS = [SP++];
    P1.H = 0x0802;                          /* the key loop's own load: P1 = 0x0802bdec */
    P1.L = 0xbdec;
    RTS;
.size op1f_sounds_key_stub, .-op1f_sounds_key_stub

.global op1f_sounds_flag_synth_at
.type op1f_sounds_flag_synth_at, STT_FUNC
op1f_sounds_flag_synth_at:
    R1 = P5;                                /* the job */
    P1.H = op1f_sounds_flag_synth;
    P1.L = op1f_sounds_flag_synth;
    JUMP (P1);                              /* (slot, job): it calls the firmware's flag and returns to the job */
.size op1f_sounds_flag_synth_at, .-op1f_sounds_flag_synth_at

.global op1f_sounds_flag_drum_at
.type op1f_sounds_flag_drum_at, STT_FUNC
op1f_sounds_flag_drum_at:
    R1 = P5;
    P1.H = op1f_sounds_flag_drum;
    P1.L = op1f_sounds_flag_drum;
    JUMP (P1);
.size op1f_sounds_flag_drum_at, .-op1f_sounds_flag_drum_at

.global op1f_sounds_raw_synth_at
.type op1f_sounds_raw_synth_at, STT_FUNC
op1f_sounds_raw_synth_at:
    R1 = R4 + R1;                           /* the job's own: its string of the recording's path */
    R0 = R3;                                /* the job's own: the slot */
    [--SP] = RETS;
    [--SP] = R0;
    [--SP] = R2;
    SP += -12;
    R0 = P5;                                /* (job, the job's path): answers the path to load */
    CALL op1f_sounds_raw_synth;
    SP += 12;
    R1 = R0;
    R2 = [SP++];
    R0 = [SP++];
    RETS = [SP++];
    P1.H = 0x8d4e;                          /* the job's own call, made as a jump: 0x8d4ef984 */
    P1.L = 0xf984;
    JUMP (P1);
.size op1f_sounds_raw_synth_at, .-op1f_sounds_raw_synth_at

.global op1f_sounds_raw_drum_at
.type op1f_sounds_raw_drum_at, STT_FUNC
op1f_sounds_raw_drum_at:
    R1 = R3 + R4;                           /* the job's own */
    [--SP] = RETS;
    [--SP] = R0;                            /* the slot */
    [--SP] = R2;
    SP += -12;
    R0 = P5;
    CALL op1f_sounds_raw_drum;              /* (job, the job's path): answers the path to load */
    SP += 12;
    R1 = R0;
    R2 = [SP++];
    R0 = [SP++];
    SP += -12;
    P1.H = 0x8d4e;                          /* the job's own call: 0x8d4ef9b0 */
    P1.L = 0xf9b0;
    CALL (P1);
    SP += 12;
    RETS = [SP++];
    R0 = [FP + -0x40];                      /* the job's own load behind its call */
    RTS;
.size op1f_sounds_raw_drum_at, .-op1f_sounds_raw_drum_at

.global op1f_sounds_copy_synth_at
.type op1f_sounds_copy_synth_at, STT_FUNC
op1f_sounds_copy_synth_at:
    R0 = R1;                                /* the job's own: the slot file's string */
    R0 += -28;
    [--SP] = RETS;
    [--SP] = R0;
    SP += -12;
    R2 = R0;                                /* base 58: the slot file's string, for a take */
    R0 = P5;                                /* (job, the job's source, the slot file's): the source to copy from, or 0 */
    CALL op1f_sounds_copy_synth;
    SP += 12;
    R1 = R0;
    R0 = [SP++];
    RETS = [SP++];
    CC = R1 == 0;                           /* 0: the recording was taken by rename, no copy */
    IF !CC JUMP .Lcopy_synth;
    RTS;
.Lcopy_synth:
    P1.H = 0x8d4e;                          /* the job's own call, made as a jump: 0x8d4ea984 */
    P1.L = 0xa984;
    JUMP (P1);
.size op1f_sounds_copy_synth_at, .-op1f_sounds_copy_synth_at

.global op1f_sounds_copy_drum_at
.type op1f_sounds_copy_drum_at, STT_FUNC
op1f_sounds_copy_drum_at:
    R1 = R0;                                /* the job's own: the source's string, then the slot file's */
    R0 += -28;
    [--SP] = RETS;
    [--SP] = R0;
    SP += -12;
    R2 = R0;                                /* base 58: the slot file's string, for a take */
    R0 = P5;
    CALL op1f_sounds_copy_drum;             /* (job, the job's source, the slot file's): the source, or 0 */
    SP += 12;
    R1 = R0;
    R0 = [SP++];
    RETS = [SP++];
    CC = R1 == 0;                           /* 0: the recording was taken by rename, no copy */
    IF !CC JUMP .Lcopy_drum;
    RTS;
.Lcopy_drum:
    P1.H = 0x8d4e;                          /* the job's own call, made as a jump: 0x8d4ea984 */
    P1.L = 0xa984;
    JUMP (P1);
.size op1f_sounds_copy_drum_at, .-op1f_sounds_copy_drum_at

.global op1f_sounds_page_entry
.type op1f_sounds_page_entry, STT_FUNC
op1f_sounds_page_entry:
    [--SP] = RETS;
    [--SP] = R0;
    SP += -12;
    CALL op1f_sounds_page_kept;             /* (slot): the read's vector to hand back as it stands, or 0 */
    SP += 12;
    CC = R0 == 0;
    R1 = [SP++];
    RETS = [SP++];
    IF CC JUMP .Lpage_read;
    RTS;                                    /* the page takes the vector as it stands */
.Lpage_read:
    R0 = R1;                                /* the slot */
    P1.H = op1f_sounds_page_room;
    P1.L = op1f_sounds_page_room;
    JUMP (P1);                              /* the read as before, from the instructions under the jump */
.size op1f_sounds_page_entry, .-op1f_sounds_page_entry

/* The trampoline's room, in the pack's zeroed data: the eight bytes it copies, and eight for the jump back. */
.section .bss
.balign 4
.global op1f_sounds_page_room
.type op1f_sounds_page_room, STT_OBJECT
op1f_sounds_page_room:
    .space 16
.size op1f_sounds_page_room, .-op1f_sounds_page_room
