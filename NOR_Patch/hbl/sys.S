/* OS syscall stubs (libdataplus numbering, verified against table 0x80376B2C on C104):
 * r0 = number, jump through the dispatcher pointer stored at 0x74000000. */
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
SYSCALL sys_open, 0x37
SYSCALL sys_close, 0x38
SYSCALL sys_get_filesize, 0x3a
SYSCALL sys_read, 0x3c
SYSCALL sys_create, 0x34
SYSCALL sys_delete, 0x35
SYSCALL sys_write, 0x3d
SYSCALL sys_findfirst, 0x3f
SYSCALL sys_findnext, 0x40
SYSCALL sys_findclose, 0x41
