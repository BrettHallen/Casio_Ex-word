/* 400,000 bytes that BIGTEST can check: x = x * 69069 + 1, starting from 1 */
	.section .rodata
	.balign 4
	.global _table, _table_end
_table:
	.set	x, 1
	.rept	100000
	.set	x, (x * 69069 + 1) & 0xffffffff
	.long	x
	.endr
_table_end:
