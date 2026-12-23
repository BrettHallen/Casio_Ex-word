/* HBL entry + exec stub.
 * _entry (0x74000810): saves the OS caller's r8-r14/PR on its stack, calls hbl_main(os_arg, dispatcher, save).
 * If hbl_main returns, restores and returns its value to the OS.
 * The run stub below is copied onto the OS stack and does the loading (see its comment). */
	.section .text.entry,"ax"
	.global _entry
_entry:
	mov.l	r14,@-r15
	mov.l	r13,@-r15
	mov.l	r12,@-r15
	mov.l	r11,@-r15
	mov.l	r10,@-r15
	mov.l	r9,@-r15
	mov.l	r8,@-r15
	sts.l	pr,@-r15
	mov.l	.Lmain,r0
	jsr	@r0
	mov	r15,r6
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
.Lmain:	.long	_hbl_main

	.text
	.balign 4
	.global _stub_start, _stub_end
/* Run stub, copied to (save frame - 0x400) on the OS stack (outside the 0x74000000 window, so a program can't
 * overwrite it). Called as stub(fd, size, os_arg, save). Loads the program at 0x74000800 and CALLS it; when it
 * returns, reloads \\crd0\SDBOOT.BIN (the launcher) and re-enters it, so you come back to the list.
 * If anything fails it unwinds to the saved OS frame and returns -2 (back to the menu).
 * r8 os_arg, r9 save frame, r12 fd, r13 size, r14 bytes read (all restored from the frame at the end). */
_stub_start:
	mov	r6,r8
	mov	r7,r9
	bsr	2f			/* PR = address of 2: (inside the stub) */
	nop
2:	sts	pr,r15
	add	#-32,r15		/* own stack just below the stub */
	mov	r4,r12
	mov	r5,r13
	bsr	.Lsub_load
	nop
	bf	.Lfail
	mov	r8,r4			/* run the program: entry(os_arg, dispatcher) */
	mov.l	.Ldisp,r5
	mov.l	@r5,r5
	mov.l	.Lentry,r1
	jsr	@r1
	nop
	mova	.Lpath,r0		/* program returned: reload the launcher */
	mov	r0,r4
	mov	#1,r5
	mov.l	.Lopen,r0
	mov.l	.Ldisp,r1
	mov.l	@r1,r1
	jsr	@r1
	nop
	cmp/pz	r0
	bf	.Lfail
	mov	r0,r12
	mov	r0,r4
	mov.l	.Lsize,r0
	mov.l	.Ldisp,r1
	mov.l	@r1,r1
	jsr	@r1
	nop
	mov	r0,r13
	mov.l	.Lmax,r1
	cmp/hi	r1,r13			/* size > max ? */
	bt	.Lfail_close
	mov	#20,r1
	cmp/ge	r1,r13			/* size >= 20 ? */
	bf	.Lfail_close
	bsr	.Lsub_load
	nop
	bf	.Lfail
	mov	r8,r4			/* re-enter the launcher on the original OS frame */
	mov.l	.Ldisp,r5
	mov.l	@r5,r5
	mov.l	.Lentry,r1
	mov	r9,r15
	lds.l	@r15+,pr
	mov.l	@r15+,r8
	mov.l	@r15+,r9
	mov.l	@r15+,r10
	mov.l	@r15+,r11
	mov.l	@r15+,r12
	mov.l	@r15+,r13
	jmp	@r1
	mov.l	@r15+,r14
.Lfail_close:
	mov	r12,r4
	mov.l	.Lclose,r0
	mov.l	.Ldisp,r1
	mov.l	@r1,r1
	jsr	@r1
	nop
.Lfail:
	mov	r9,r15
	lds.l	@r15+,pr
	mov.l	@r15+,r8
	mov.l	@r15+,r9
	mov.l	@r15+,r10
	mov.l	@r15+,r11
	mov.l	@r15+,r12
	mov.l	@r15+,r13
	mov.l	@r15+,r14
	rts
	mov	#-2,r0

/* read r13 bytes of fd r12 to 0x74000800, close, flush caches. T = (read == r13) */
.Lsub_load:
	sts.l	pr,@-r15
	mov	r12,r4
	mov.l	.Lload,r5
	mov	r13,r6
	mov.l	.Lread,r0
	mov.l	.Ldisp,r1
	mov.l	@r1,r1
	jsr	@r1
	nop
	mov	r0,r14
	mov	r12,r4
	mov.l	.Lclose,r0
	mov.l	.Ldisp,r1
	mov.l	@r1,r1
	jsr	@r1
	nop
	mov.l	.Lload,r1
	mov	r13,r2
	add	#64,r2
	add	r1,r2
1:	.word	0x01b3			/* ocbwb @r1 */
	.word	0x01e3			/* icbi  @r1 */
	add	#32,r1
	cmp/hs	r2,r1
	bf	1b
	.word	0x00ab			/* synco */
	lds.l	@r15+,pr
	rts
	cmp/eq	r13,r14
	.balign 4
.Lload:	.long	0x74000800
.Lentry: .long	0x74000810
.Ldisp:	.long	0x74000000
.Lmax:	.long	0x7800
.Lread:	.long	0x3c
.Lclose: .long	0x38
.Lopen:	.long	0x37
.Lsize:	.long	0x3a
.Lpath:	.asciz	"\\\\crd0\\SDBOOT.BIN"
	.balign 4
_stub_end:
