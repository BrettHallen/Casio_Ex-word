OUTPUT_ARCH(sh)
ENTRY(_entry)
SECTIONS
{
    . = 0x74000800;
    .hdr : { KEEP(*(.sdhdr)) }
    ASSERT(SIZEOF(.hdr) == 0x10, "SDBOOT header must be 16 bytes")
    .text : { *(.text.entry) *(.text*) *(.rodata*) *(.data*) }
    ASSERT(_entry == 0x74000810, "Entry must be 0x74000810")
    .bss : { *(.bss*) *(COMMON) }
    ASSERT(SIZEOF(.bss) == 0, "No .bss (not zeroed by SDLOAD)")
    ASSERT(. <= 0x74008000, "SDBOOT image too big for the 30 KB window")
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
