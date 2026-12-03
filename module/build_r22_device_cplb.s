/* R22: the data CPLBs' registers read and written, for module/build_r22_device_cplb.cpp.
 *
 * void op1f_dcplb_read(u32* out): out[0] the data memory control (L1DM_DCTL, 0x1fc00004), out[1..16] the 16 DCPLB
 * addresses (0x1fc00100..), out[17..32] the 16 DCPLB data words (0x1fc00200..). Core registers, one load an
 * instruction (a core register may not be loaded in parallel with another access), interrupts off. R0-R3, P0-P2.
 *
 * void op1f_dcplb_write(const u32* job): job[0..3] the addresses of four DCPLB data registers, job[4..7] their new
 * values (a job of fewer writes repeats one). Written with the data CPLBs off, as the Blackfin+ Programming
 * Reference asks for a change of a CPLB ("the corresponding group of sixteen CPLBs must be disabled by clearing the
 * ENCPLB bit", 7-17): interrupts off, SSYNC, ENCPLB (bit 1 of L1DM_DCTL) cleared, CSYNC, the four stores, CSYNC,
 * the control word back, CSYNC, SSYNC, interrupts on. While ENCPLB is clear nothing is cached, so every value and
 * address is in a register before, and the stack is used only outside that window. A dry pass with the control word
 * unchanged and the stores sent to four words of the base's own comes first, so that the window's instructions are
 * in the instruction cache when the real pass runs. The instruction CPLBs are not touched. R0-R3, P0-P2; R4-R7 and
 * P3-P5 pushed and popped. */
.text
.align 2
.global op1f_dcplb_read
.type op1f_dcplb_read, STT_FUNC
op1f_dcplb_read:
    P0 = R0;
    P1.H = 0x1fc0;
    P1.L = 0x0004;
    CLI R3;
    R1 = [P1];
    [P0++] = R1;
    P1.L = 0x0100;
    P2 = 16 (X);
    LSETUP (.Lr22_a, .Lr22_b) LC0 = P2;
.Lr22_a:
    R1 = [P1++];
.Lr22_b:
    [P0++] = R1;
    P1.L = 0x0200;
    LSETUP (.Lr22_c, .Lr22_d) LC0 = P2;
.Lr22_c:
    R1 = [P1++];
.Lr22_d:
    [P0++] = R1;
    STI R3;
    RTS;
.size op1f_dcplb_read, .-op1f_dcplb_read

.global op1f_dcplb_write
.type op1f_dcplb_write, STT_FUNC
op1f_dcplb_write:
    [--SP] = (R7:4, P5:3);
    [--SP] = R0;
    P0 = R0;
    R4 = [P0 + 16];
    R5 = [P0 + 20];
    R6 = [P0 + 24];
    R7 = [P0 + 28];
    P1.H = 0x1fc0;
    P1.L = 0x0004;
    P2.H = r22_dry;
    P2.L = r22_dry;
    P3 = P2;
    P4 = P2;
    P5 = P2;
    R1 = 0;                         /* the dry pass: the control word written as it is */
.Lr22_pass:
    CLI R3;
    SSYNC;
    R0 = [P1];
    R1 = R1 & R0;                   /* the real pass: the control word without ENCPLB */
    CC = R1 == 0;
    IF !CC JUMP .Lr22_off;
    R1 = R0;
.Lr22_off:
    [P1] = R1;
    CSYNC;
    [P2] = R4;
    [P3] = R5;
    [P4] = R6;
    [P5] = R7;
    CSYNC;
    [P1] = R0;
    CSYNC;
    SSYNC;
    STI R3;
    R1.H = r22_dry;
    R1.L = r22_dry;
    R0 = P2;
    CC = R0 == R1;
    IF !CC JUMP .Lr22_done;
    P0 = [SP];                      /* the real pass: the four registers' addresses */
    P2 = [P0];
    P3 = [P0 + 4];
    P4 = [P0 + 8];
    P5 = [P0 + 12];
    R1 = -3 (X);                    /* every bit but bit 1 */
    JUMP .Lr22_pass;
.Lr22_done:
    SP += 4;
    (R7:4, P5:3) = [SP++];
    RTS;
.size op1f_dcplb_write, .-op1f_dcplb_write
.section .bss
.balign 4
r22_dry: .space 4
