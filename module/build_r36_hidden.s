/* Step R36: the sounds' folder of an engine pack taken off, left out of the sound list. The stub for the place
 * 0x8d4fd55e (profiles/op1f-1.7.3.json, group base, form "call"); the logic is in the hidden-folders unit
 * (module/build_r36_hidden.cpp).
 *
 * The place is the walker of the sound folders' call that asks the next entry of the top folder it walks: the loader
 * puts a call of op1f_hidden_next_stub over its eight bytes, and the firmware's own RTS of the stub's answer lands
 * behind them, as the firmware's call did. What the stub needs there, read in a listing of the walker
 * (tools/bfin_sweep.py) and of its four callers (tools/bfin_callers.py on the walker's entry):
 *   - R0 the handle of the top folder, as the firmware's call takes it;
 *   - P5 the address of the counter of the pass, the walker's third argument (callee-saved, so live at the call);
 *   - the word at FP + 0x14, the walker's fourth argument: 1 for the factory's pass, 0 for the user's;
 *   - nothing but R0 read after the call among the registers a call may change.
 * The stub hands the three to op1f_hidden_next(handle, counter, content), compiled code, which answers as the
 * firmware's call: an entry, or 0 at the end. It pushes RETS, gives the compiled code its twelve bytes of argument
 * space (SP += -12 after the push) and takes them back before its pop (SP += 12), so that nothing of the walker's
 * frame is written. The stack it takes: 16 bytes.
 */
.section .text
.align 2

.global op1f_hidden_next_stub
.type op1f_hidden_next_stub, STT_FUNC
op1f_hidden_next_stub:
    R1 = P5;                                /* the counter of the pass */
    R2 = [FP + 0x14];                       /* 1 the factory's pass, 0 the user's */
    [--SP] = RETS;
    SP += -12;
    CALL op1f_hidden_next;                  /* (handle, counter, content): the entry, or 0 */
    SP += 12;
    RETS = [SP++];
    RTS;
.size op1f_hidden_next_stub, .-op1f_hidden_next_stub
