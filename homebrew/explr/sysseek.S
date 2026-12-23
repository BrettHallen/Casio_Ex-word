/* extra syscall stubs (not in sys.S): seek. r0=num, jump through [0x74000000]. */
.macro SYSCALL2 name, num
.global _\name
.balign 4
_\name:
    mov.l 1f,r0
    mov.l 2f,r1
    mov.l @r1,r1
    jmp @r1
    nop
.balign 4
1:  .long \num
2:  .long 0x74000000
.endm
.text
SYSCALL2 sys_seek, 0x3b
