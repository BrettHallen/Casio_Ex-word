/* NDUMP: CASIODICPLUGIN10 header + entry at 0x70000080 (as ../sdload/start.S), plus one system call sdload/sys.S doesn't have. */
.section .header,"a"
.ascii "CASIODICPLUGIN10"
.ascii "ndump\0\0\0\0\0\0\0\0\0\0\0"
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
.Lmain: .long _ndump_main

.text
.global _sys_dict_info
.balign 4
_sys_dict_info:
    mov.l   1f,r0
    mov.l   2f,r1
    mov.l   @r1,r1
    jmp     @r1
    nop
.balign 4
1:  .long 0x6d
2:  .long 0x74000000
