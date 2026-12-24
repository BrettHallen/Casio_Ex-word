/* Header of a NAME.BIG. The stack size comes from the linker: --defsym=__big_stack=0x40000 */
	.section .bighdr,"a"
	.ascii	"EXWBIGAPP1\0\0\0\0\0\0"
	.long	0x8ca00000, 0, __big_end, __big_stack, _big_main, 0
	.space	24
