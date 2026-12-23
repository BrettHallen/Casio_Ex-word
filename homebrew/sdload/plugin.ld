OUTPUT_ARCH(sh)
ENTRY(_start)
SECTIONS
{
    . = 0x70000000;
    .header : { KEEP(*(.header)) }
    ASSERT(SIZEOF(.header) == 0x80, "Header must be 128 bytes")
    .text : { *(.text.start) *(.text*) *(.rodata*) }
    ASSERT(_start == 0x70000080, "Entry must be 0x70000080")
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
    .data : { *(.data*) *(.bss*) *(COMMON) }
    ASSERT(SIZEOF(.data) == 0, "No .data/.bss allowed (plugin code runs from flash)")
}
