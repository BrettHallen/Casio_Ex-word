/*
 * UPDADN2.BIN start-up for the DATAPLUS 4 (L-series) Test Menu "OS UPDATE" loader.
 * The DP4 loader (L823 OS 0x80053402, BIOS 0x800042c8) checks the header string,
 * then takes the load address from +0x30 and the entry from +0x34. Casio's own
 * DP4 updater (sys0 file UPDADN2.BIN) uses 0x8809ff80 / 0x880a0000; so do we.
 */
.section .header,"a"
.ascii "CASIO LY80x ADDIN MODULE FOR RELEASE ROM\0"
.balign 16,0
.long 0x8809ff80
.long _start
.space 72

.section .text.start,"ax"
.global _start
_start:
    /* keep the loader's arguments and SR */
    mov     r4,r8
    mov     r5,r9
    stc     sr,r10
    /* mask interrupts (SR.IMASK = 15), keep the CPU mode */
    stc     sr,r0
    mov     #0xf0,r1
    extu.b  r1,r1
    or      r1,r0
    ldc     r0,sr
    mov.l   .Lstack,r15
    /* zero .bss */
    mov.l   .Lbss,r1
    mov.l   .Lebss,r2
    mov     #0,r3
1:  cmp/hs  r2,r1
    bt      2f
    mov.l   r3,@r1
    bra     1b
    add     #4,r1
2:  mov.l   .Lsave,r1
    mov.l   r8,@r1
    mov.l   r9,@(4,r1)
    mov.l   r10,@(8,r1)
    mov.l   .Lmain,r0
    jsr     @r0
    mov     #0,r4
.Lhalt:
    bra     .Lhalt
    nop
.balign 4
.Lstack: .long __stack_top
.Lbss:   .long __bss_start
.Lebss:  .long __bss_end
.Lmain:  .long _main
.Lsave:  .long _upd_regs
