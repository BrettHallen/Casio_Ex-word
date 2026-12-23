/* SDLOAD: CASIODICPLUGIN10 header + entry at 0x70000080 (same layout as built-ins). */
.section .header,"a"
.ascii "CASIODICPLUGIN10"
.ascii "sdload\0\0\0\0\0\0\0\0\0\0"
.long 0x01000000, 0
.ascii "L000"
.long 0x70000000, 0x74000000, 0x00008000
.space 0x80 - 0x38, 0

.section .text.start,"ax"
.global _start
_start:
    sts.l   pr,@-r15
    mov.l   .Lmain,r0
    jsr     @r0
    nop
    lds.l   @r15+,pr
    rts
    nop
.balign 4
.Lmain: .long _sdload_main
