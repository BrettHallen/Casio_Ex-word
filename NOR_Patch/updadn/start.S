/*
 * UPDADN2/3.BIN start-up for the Test Menu "OS UPDATE" loader.
 * Header layout and load address from TheRainbowPhoenix's
 * Exword-bootloader-probe / EXWord-Explorer updater (common/start.S).
 * The loader copies the file to 0x8c18ff80 and jumps to 0x8c190000.
 */
.section .header,"a"
#if defined(HDR_CY46X)
/* DP7 XD-N4800 (CY468) loader expects "CY46x" (read from its NOR dump) */
.ascii "CASIO CY46x ADDIN MODULE FOR RELEASE ROM\0"
#elif defined(HDR_CY10X2)
/* DP6 XD-B9800 (CY167) loader expects "CY10x2" */
.ascii "CASIO CY10x2ADDIN MODULE FOR RELEASE ROM\0"
#else
.ascii "CASIO CY10x ADDIN MODULE FOR RELEASE ROM\0"
#endif
.balign 16,0
.long 0x8c18ff80
.long _start
.space 72

.section .text.start,"ax"
.global _start
_start:
    /* keep the loader's arguments and SR; restored before OS file calls */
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
