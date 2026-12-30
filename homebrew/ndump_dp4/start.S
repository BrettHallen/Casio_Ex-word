/* NDUMP for DATAPLUS 4: CASIODICPLUGIN10 header, entry at 0x70000080, system calls through *(0x74000000).
 * The call numbers were checked against the XD-SP9500 (L823) and XD-SF6200 (L850) firmware. */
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

.macro SYSCALL name, num
.global _\name
.balign 4
_\name:
    mov.l   1f,r0
    mov.l   2f,r1
    mov.l   @r1,r1
    jmp     @r1
    nop
.balign 4
1:  .long \num
2:  .long 0x74000000
.endm
.text
SYSCALL sys_create, 0x34
SYSCALL sys_delete, 0x35
SYSCALL sys_open, 0x37
SYSCALL sys_close, 0x38
SYSCALL sys_get_filesize, 0x3a
SYSCALL sys_read, 0x3c
SYSCALL sys_write, 0x3d
SYSCALL sys_dict_info, 0x6d
