/* ex_pforth.h - what pForth's own files need to know about the EX-word. pf_all.h includes it last (PF_USER_INC2), pf_io.h
 * includes the first half (PF_USER_FILEIO). See ex_guard.c for the checks. */
#ifndef EX_PFORTH_FILES
#define EX_PFORTH_FILES
typedef struct ex_file FileStream;
extern FileStream ex_stdin, ex_stdout;          /* only their addresses are used */
#define PF_STDIN  (&ex_stdin)
#define PF_STDOUT (&ex_stdout)
FileStream *sdOpenFile(const char *name, const char *mode);
cell_t sdFlushFile(FileStream *f);
cell_t sdReadFile(void *to, cell_t size, int32_t n, FileStream *f);
cell_t sdWriteFile(const void *from, cell_t size, int32_t n, FileStream *f);
cell_t sdSeekFile(FileStream *f, file_offset_t at, int32_t how);
file_offset_t sdTellFile(FileStream *f);
cell_t sdCloseFile(FileStream *f);
cell_t sdRenameFile(const char *from, const char *to);
cell_t sdDeleteFile(const char *name);
cell_t sdInputChar(FileStream *f);
ThrowCode sdResizeFile(FileStream *f, uint64_t size);
#define PF_SEEK_SET 0
#define PF_SEEK_CUR 1
#define PF_SEEK_END 2
#define PRT(x)
#endif

#if defined(_pf_core_h) && !defined(EX_PFORTH_GUARD)
#define EX_PFORTH_GUARD
extern int ex_count;                            /* down to -1: time to look at the keys and the screen */
int ex_poll(void);                              /* true: the break key was pressed */
extern uint8_t ex_kind[];                       /* per primitive: 0 = nothing to check */
int ex_check(cell_t token, cell_t tos, const cell_t *sp, const cell_t *rp);     /* 0 or a THROW code */

#define EX_THROW(why) { M_THROW(why); InsPtr = PF_VM_NULL; Token = ID_NOOP; }
/* before a word made of other words is entered */
#define PF_GUARD_CALL \
	{ \
		int why = 0; \
		if (--ex_count < 0 && ex_poll()) why = -28; \
		else if (TORPTR - gCurrentTask->td_ReturnLimit < 40) why = -5; \
		else if ((ucell_t)Token >= (ucell_t)CODE_SIZE || (Token & 3)) why = -9; \
		if (why) { EX_THROW(why); break; } \
	}
/* before a primitive is executed. An empty stack has STKPTR one above td_StackBase, as the top is kept in TOS */
#define PF_GUARD_PRIMITIVE \
	{ \
		int why = 0; \
		if (--ex_count < 0 && ex_poll()) why = -28; \
		else if (STKPTR > gCurrentTask->td_StackBase + 1) why = -4; \
		else if (STKPTR < gCurrentTask->td_StackLimit + 8) why = -3; \
		else if (TORPTR - gCurrentTask->td_ReturnLimit < 40) why = -5; \
		else if (ex_kind[Token]) why = ex_check(Token, TOS, STKPTR, TORPTR); \
		if (why) EX_THROW(why); \
	}
#define PF_GUARD_TEXTS \
	case -5:  s = "Return stack overflow!"; break; \
	case -6:  s = "Return stack underflow!"; break; \
	case -9:  s = "Invalid memory address!"; break; \
	case -10: s = "Division by zero!"; break; \
	case -23: s = "Address not aligned!"; break; \
	case -28: s = "Break"; break;
#endif
