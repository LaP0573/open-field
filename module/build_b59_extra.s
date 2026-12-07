/* Base 59: extra sounds, on OS 1.7.3: the stub at the synth's render call in each audio block (0x11a05f84).
 *
 * The base's table puts a CALL.a to op1f_extra_stub over the eight bytes there: the firmware's call of the synth's
 * render and the short jump behind it, which went on to 0x11a058a8. So this stub never returns to the CALL.a's own
 * return address: it calls op1f_extra_render (module/build_b59_extra.cpp) with R0 to R2 as it found them, which renders
 * the extra sound when one is asked for and then the live sound, and goes on to 0x11a058a8 with the answer of the live
 * render in R0, as the firmware's jump did.
 *
 * The registers: the place is a call of compiled code to a compiled function, so R0 to R3, P0 to P2, ASTAT and RETS
 * hold nothing the caller keeps after it, and the L registers are 0 as at every such call. op1f_extra_render is compiled
 * code and keeps what compiled code keeps. The stub gives it its twelve bytes of argument space; SP is as it came
 * when the stub jumps on.
 */
.section .text
.align 2

.global op1f_extra_stub
.type op1f_extra_stub, STT_FUNC
op1f_extra_stub:
    SP += -12;                          /* the argument space of the call */
    CALL op1f_extra_render;             /* (r0, r1, r2) as they came; R0: the live render's answer */
    SP += 12;
    P0.H = 0x11a0;                      /* on where the firmware's jump went: 0x11a058a8 */
    P0.L = 0x58a8;
    JUMP (P0);
.size op1f_extra_stub, .-op1f_extra_stub

/* The same at the drum's render call (0x11a05f7c), the eight bytes right before the synth's: the firmware's
 * call of the drum's render and the short jump behind it, which went on to 0x11a058a8 too. op1f_extra_render_drum
 * renders the extra sound when one is asked for and then the live drum sound.
 */
.global op1f_extra_drum_stub
.type op1f_extra_drum_stub, STT_FUNC
op1f_extra_drum_stub:
    SP += -12;                          /* the argument space of the call */
    CALL op1f_extra_render_drum;        /* (r0, r1, r2) as they came; R0: the live render's answer */
    SP += 12;
    P0.H = 0x11a0;                      /* on where the firmware's jump went: 0x11a058a8 */
    P0.L = 0x58a8;
    JUMP (P0);
.size op1f_extra_drum_stub, .-op1f_extra_drum_stub
