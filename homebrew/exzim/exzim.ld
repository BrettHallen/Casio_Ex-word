OUTPUT_ARCH(sh)
ENTRY(_entry)
SECTIONS
{
    . = 0x74000800;
    .hdr : { KEEP(*(.sdhdr)) }
    ASSERT(SIZEOF(.hdr) == 0x10, "SDBOOT header must be 16 bytes")
    .text : { *(.text.entry) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
    ASSERT(_entry == 0x74000810, "Entry must be 0x74000810")
    .bss : { *(.bss*) *(COMMON) }
    ASSERT(SIZEOF(.bss) == 0, "No .bss (not zeroed by the loader)")
    _heap = .;   /* everything from here to 0x74008000 is working memory */
    ASSERT(_heap <= 0x74003800, "EXZIM image too big: no room left for the game")
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
