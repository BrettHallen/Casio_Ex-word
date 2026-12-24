/* Layout of a NAME.BIG: header, code, data, then .bss, which is not in the file */
OUTPUT_ARCH(sh)
ENTRY(_big_main)
SECTIONS
{
    . = 0x8ca00000;
    .hdr : { KEEP(*(.bighdr)) }
    ASSERT(SIZEOF(.hdr) == 64, "header must be 64 bytes")
    .text : { *(.text*) *(.rodata*) *(.data*) . = ALIGN(32); }
    .bss : { *(.bss*) *(COMMON) . = ALIGN(32); }
    __big_end = .;
    ASSERT(. <= 0x8cc00000 - __big_stack, "too big for the 2 MB with its stack")
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
