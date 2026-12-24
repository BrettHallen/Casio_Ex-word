/* ex_guard.c - checks before each step of a Forth program.
 *
 * pForth trusts the program, as Forths do. On a PC a bad address ends in "Segmentation fault". Here there is no operating system
 * to catch it: a wrong @ freezes the EX-word until RESET, and a wrong ! can damage the dictionary's own data. So a bad address, a
 * wrong return stack and a division by zero give a normal Forth error instead.
 * Reading is allowed in our 2 MB, the RAM and the ROM, writing only in our 2 MB. Hardware registers are refused. */
#include "pf_all.h"
#include "../../big/big.h"

int ex_count;
enum { READ1 = 1, READ2, READ4, WRITE1, WRITE2, WRITE4, MOVE, FILL, SHOW, FILLIN, SPAN, COMPARE, FILE_IN, FILE_OUT, RETURN, CALL, DEEP,
	DIV, BLOCK, SPSET, RPSET };
uint8_t ex_kind[NUM_PRIMITIVES + 1];

void ex_guard_init(void)
{
	static const struct { short id; uint8_t kind; } list[] = {
		{ ID_FETCH, READ4 }, { ID_STORE, WRITE4 }, { ID_PLUS_STORE, WRITE4 }, { ID_CFETCH, READ1 }, { ID_CSTORE, WRITE1 },
		{ ID_WORD_FETCH, READ2 }, { ID_WORD_STORE, WRITE2 }, { ID_CMOVE, MOVE }, { ID_CMOVE_UP, MOVE }, { ID_FILL, FILL },
		{ ID_TYPE, SHOW }, { ID_DUMP, SHOW }, { ID_ACCEPT_P, FILLIN }, { ID_SCAN, SPAN }, { ID_SKIP, SPAN }, { ID_COMPARE, COMPARE },
		{ ID_FILE_WRITE, FILE_OUT }, { ID_FILE_READ, FILE_IN }, { ID_FIND, READ1 }, { ID_FINDNFA, READ1 }, { ID_NUMBERQ_P, READ1 },
		{ ID_EXIT, RETURN }, { ID_EXECUTE, CALL }, { ID_CATCH, CALL }, { ID_PICK, DEEP }, { ID_ROLL, DEEP },
		{ ID_DIVIDE, DIV }, { ID_D_UMSMOD, DIV }, { ID_D_MUSMOD, DIV }, { ID_FREE, BLOCK }, { ID_RESIZE, BLOCK },
		{ ID_SP_STORE, SPSET }, { ID_RP_STORE, RPSET },
	};
	unsigned i;
	for (i = 0; i < sizeof list / sizeof *list; i++) ex_kind[list[i].id] = list[i].kind;
}

static int within(ucell_t a, ucell_t n, ucell_t from, ucell_t to) { return a >= from && a <= to && n <= to - a; }
static int can_write(ucell_t a, ucell_t n) { return within(a, n, BIG_BASE, BIG_END); }
static int can_read(ucell_t a, ucell_t n)
{
	return can_write(a, n) || within(a, n, 0x80000000u, 0x82000000u) || within(a, n, 0x8c000000u, 0x8d000000u);
}
static int cell_at(ucell_t a, unsigned size, int write)
{
	if (!(write ? can_write(a, size) : can_read(a, size))) return -9;
	return a & (size - 1) ? -23 : 0;
}
/* is this a place where code can go on? 0 is the return to C, and EXECUTE builds a little code on the C stack */
static int code_at(ucell_t a) { return !a || (!(a & 3) && can_write(a, 4)); }

int ex_check(cell_t token, cell_t tos, const cell_t *sp, const cell_t *rp)
{
	const pfTaskData_t *t = gCurrentTask;
	switch (ex_kind[token]) {
	case READ1: return cell_at(tos, 1, 0);
	case READ2: return cell_at(tos, 2, 0);
	case READ4: return cell_at(tos, 4, 0);
	case WRITE1: return cell_at(tos, 1, 1);
	case WRITE2: return cell_at(tos, 2, 1);
	case WRITE4: return cell_at(tos, 4, 1);
	case MOVE: return !tos || (can_read(sp[1], tos) && can_write(sp[0], tos)) ? 0 : -9;
	case FILL: return !sp[0] || can_write(sp[1], sp[0]) ? 0 : -9;
	case SHOW: return tos <= 0 || can_read(sp[0], tos) ? 0 : -9;
	case FILLIN: return tos <= 0 || can_write(sp[0], tos) ? 0 : -9;
	case SPAN: return sp[0] <= 0 || can_read(sp[1], sp[0]) ? 0 : -9;
	case COMPARE: return (tos <= 0 || can_read(sp[0], tos)) && (sp[1] <= 0 || can_read(sp[2], sp[1])) ? 0 : -9;
	case FILE_IN: return !sp[0] || can_write(sp[1], sp[0]) ? 0 : -9;
	case FILE_OUT: return !sp[0] || can_read(sp[1], sp[0]) ? 0 : -9;
	case RETURN: return rp >= t->td_ReturnBase ? -6 : code_at(*rp) ? 0 : -9;
	case CALL: return IsTokenPrimitive(tos) || (!(tos & 3) && (ucell_t)tos < (ucell_t)CODE_SIZE) ? 0 : -9;
	case DEEP: return tos >= 0 && tos < t->td_StackBase - sp + 1 ? 0 : -4;
	case DIV: return tos ? 0 : -10;
	case BLOCK: { ucell_t a = token == ID_FREE ? tos : sp[0]; return !a && token == ID_FREE ? 0 : cell_at(a - 4, 4, 1); }
	case SPSET: return (tos & 3) || (cell_t *)tos < t->td_StackLimit || (cell_t *)tos > t->td_StackBase + 1 ? -9 : 0;
	case RPSET: return (tos & 3) || (cell_t *)tos < t->td_ReturnLimit || (cell_t *)tos > t->td_ReturnBase ? -9 : 0;
	}
	return 0;
}
