/* int run_big(entry, env, stack_end): calls entry(env) on the new stack and comes back on the old one.
 * void big_exit(code): from any depth in the program, makes run_big return code.
 * The OS's interrupt code pushes on whatever stack is current (checked in the C468 firmware), so it needs no telling. */
	.text
	.balign 4
	.global _run_big, _big_exit
_run_big:
	mov.l	r14,@-r15
	mov.l	r13,@-r15
	mov.l	r12,@-r15
	mov.l	r11,@-r15
	mov.l	r10,@-r15
	mov.l	r9,@-r15
	mov.l	r8,@-r15
	sts.l	pr,@-r15
	sts.l	mach,@-r15
	sts.l	macl,@-r15
	mov.l	.Lsaved,r1
	mov.l	r15,@r1
	mov	r4,r0
	mov	r5,r4
	mov	r6,r15
	jsr	@r0
	nop
	mov	r0,r4
_big_exit:
	mov.l	.Lsaved,r1
	mov.l	@r1,r15
	mov	r4,r0
	lds.l	@r15+,macl
	lds.l	@r15+,mach
	lds.l	@r15+,pr
	mov.l	@r15+,r8
	mov.l	@r15+,r9
	mov.l	@r15+,r10
	mov.l	@r15+,r11
	mov.l	@r15+,r12
	mov.l	@r15+,r13
	rts
	mov.l	@r15+,r14
	.balign 4
.Lsaved: .long	saved
	.data
	.balign 4
saved:	.long	0
