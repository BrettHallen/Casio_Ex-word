/* ex_card.c - Forth's files, in \FORTH\ on the SD card. The card routines are those of ../../gwbasic/hal/ex_card.c.
 *
 * The OS's file calls are used in the plainest way that is known to work: whole files, read or written from start to end, one
 * open at a time. An open file is a copy in memory that goes back to the card at CLOSE-FILE or FLUSH-FILE.
 * A file that is replaced is never lost: the new one is first written to SAVE.TMP and checked, then it replaces the old file,
 * is checked again, and only then SAVE.TMP is deleted. */
#include "pf_all.h"
#include "ex.h"

#define DIR   "\\\\crd0\\FORTH\\"
#define TMP   DIR "SAVE.TMP"
#define CHUNK 0x4000
#define MAXNAME 64                                      /* longest name, without the folder */
#define MAXFILE 0x100000
enum { E_NOMEM = 1, E_NOTFOUND, E_IO, E_FULL, E_NAME, E_NOTREADY, E_BUSY };
const char *ex_error(int e)
{
	static const char *const text[] = { "", "Not enough memory", "File not found", "The card can't be read or checked", "The card is full",
		"Not a usable file name", "No card, or no \\FORTH\\ folder on it", "The file is open" };
	return text[e];
}

/* A name -> the path. No folders, no drives */
static bool path_of(char *to, const char *name)
{
	size_t n = strlen(name), i;
	if (!n || n > MAXNAME || strchr("._", name[0]) || name[n - 1] == '.') return false;
	for (i = 0; i < n; i++) if ((u8)name[i] <= ' ' || (u8)name[i] > 126 || strchr("\\/:\"<>|*?", name[i])) return false;
	strcpy(to, DIR);
	strcpy(to + sizeof DIR - 1, name);
	return true;
}
static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static bool same(const char *a, const char *b)
{
	for (; up(*a) == up(*b); a++, b++) if (!*a) return true;
	return false;
}
/* ---- whole files ---- */
static int card_read(const char *path, u8 **data, size_t *size)
{
	int fd = sys_open(path, 1), n, got, at = 0;
	if (fd < 0) return E_NOTFOUND;
	n = sys_get_filesize(fd);
	*data = n < 0 ? 0 : malloc((size_t)n + 1);
	if (!*data) { sys_close(fd); return n < 0 ? E_IO : E_NOMEM; }
	while (at < n) {
		got = sys_read(fd, *data + at, n - at > CHUNK ? CHUNK : n - at);
		if (got <= 0) { sys_close(fd); free(*data); return E_IO; }
		at += got;
	}
	sys_close(fd);
	*size = (size_t)n;
	return 0;
}
static int card_put(const char *path, const u8 *data, size_t size)
{
	static u8 back[CHUNK];
	int fd, n, e = 0; size_t at;
	sys_delete(path);
	if (sys_create(path, 1) < 0 || (fd = sys_open(path, 2)) < 0) return E_NOTREADY;      /* no card, or no FORTH folder */
	for (at = 0; !e && at < size; at += (size_t)n) {
		n = size - at > CHUNK ? CHUNK : (int)(size - at);
		if (sys_write(fd, data + at, n) != n) e = E_FULL;
	}
	sys_close(fd);
	if (e) { sys_delete(path); return e; }
	if ((fd = sys_open(path, 1)) < 0) return E_IO;
	if (sys_get_filesize(fd) != (int)size) e = E_IO;
	for (at = 0; !e && at < size; at += (size_t)n) {
		n = size - at > CHUNK ? CHUNK : (int)(size - at);
		if (sys_read(fd, back, n) != n || memcmp(back, data + at, (size_t)n)) e = E_IO;
	}
	sys_close(fd);
	return e;
}
static bool card_has(const char *path)
{
	int fd = sys_open(path, 1);
	if (fd >= 0) sys_close(fd);
	return fd >= 0;
}
static int card_write(const char *path, const u8 *data, size_t size)
{
	int e;
	if (!card_has(path)) return card_put(path, data, size);
	if ((e = card_put(TMP, data, size))) return e;
	if ((e = card_put(path, data, size))) return e;         /* SAVE.TMP stays: it has the program */
	sys_delete(TMP);
	return 0;
}

/* ---- pForth's files ---- */
struct image { struct image *next; char path[sizeof DIR + MAXNAME]; u8 *data; size_t size, room; int users; bool changed; };
struct ex_file { struct ex_file *next; struct image *im; size_t at; bool can_read, can_write; };
struct ex_file ex_stdin, ex_stdout;
static struct image *images; static struct ex_file *files;

static struct image *find_image(const char *path)
{
	struct image *i;
	for (i = images; i && !same(i->path, path); i = i->next) ;
	return i;
}
/* a wrong fileid must not be more than an error */
static bool is_open(const struct ex_file *f)
{
	const struct ex_file *i;
	for (i = files; i && i != f; i = i->next) ;
	return i != 0;
}
static bool make_room(struct image *im, size_t n)
{
	size_t room = im->room ? im->room : 512; u8 *p;
	if (n <= im->room) return true;
	if (n > MAXFILE) return false;
	while (room < n) room *= 2;
	if (!(p = realloc(im->data, room))) return false;
	im->data = p; im->room = room;
	return true;
}
static int flush_image(struct image *im)
{
	int e = im->changed ? card_write(im->path, im->data, im->size) : 0;
	if (!e) im->changed = false;
	return e;
}
FileStream *sdOpenFile(const char *name, const char *mode)
{
	char path[sizeof DIR + MAXNAME]; struct image *im; struct ex_file *f; int e = 0; bool create = mode[0] == 'w', plus = strchr(mode, '+') != 0;
	if ((mode[0] != 'r' && !create) || !path_of(path, name) || same(path, TMP)) return 0;
	im = find_image(path);
	if (im && create) return 0;
	if (!(f = calloc(1, sizeof *f))) return 0;
	if (!im) {
		if (!(im = calloc(1, sizeof *im))) { free(f); return 0; }
		strcpy(im->path, path);
		/* a new file goes on the card at once, so that a missing card or folder is noticed here and not at CLOSE-FILE */
		if (create) { if (card_has(path)) im->changed = true; else e = card_put(path, 0, 0); }
		else if (!(e = card_read(path, &im->data, &im->size))) im->room = im->size + 1;
		if (e) { free(im); free(f); return 0; }
		im->next = images; images = im;
	}
	im->users++;
	f->im = im; f->can_read = !create || plus; f->can_write = create || plus;
	f->next = files; files = f;
	return f;
}
cell_t sdReadFile(void *to, cell_t size, int32_t n, FileStream *f)
{
	size_t want = (size_t)n * (size_t)size;
	if (!is_open(f) || !f->can_read || n <= 0) return 0;
	if (f->at >= f->im->size) return 0;
	if (want > f->im->size - f->at) want = f->im->size - f->at;
	memcpy(to, f->im->data + f->at, want);
	f->at += want;
	return (cell_t)(want / (size_t)size);
}
cell_t sdWriteFile(const void *from, cell_t size, int32_t n, FileStream *f)
{
	size_t len = (size_t)n * (size_t)size; struct image *im;
	if (!is_open(f) || !f->can_write || n < 0) return -1;
	if (!n) return 0;
	im = f->im;
	if (len > MAXFILE || f->at > MAXFILE || !make_room(im, f->at + len)) return 0;
	if (f->at > im->size) memset(im->data + im->size, 0, f->at - im->size);
	memcpy(im->data + f->at, from, len);
	f->at += len;
	if (f->at > im->size) im->size = f->at;
	im->changed = true;
	return n;
}
cell_t sdInputChar(FileStream *f)
{
	return is_open(f) && f->can_read && f->at < f->im->size ? f->im->data[f->at++] : -1;
}
cell_t sdSeekFile(FileStream *f, file_offset_t at, int32_t how)
{
	if (!is_open(f)) return -1;
	if (how == PF_SEEK_CUR) at += (file_offset_t)f->at;
	if (how == PF_SEEK_END) at += (file_offset_t)f->im->size;
	if (at < 0) return -1;
	f->at = (size_t)at;
	return 0;
}
file_offset_t sdTellFile(FileStream *f) { return is_open(f) ? (file_offset_t)f->at : -1; }
ThrowCode sdResizeFile(FileStream *f, uint64_t size)
{
	struct image *im;
	if (!is_open(f) || !f->can_write || size > MAXFILE || !make_room(f->im, (size_t)size)) return THROW_RESIZE_FILE;
	im = f->im;
	if (size > im->size) memset(im->data + im->size, 0, (size_t)size - im->size);
	im->size = (size_t)size;
	im->changed = true;
	return 0;
}
cell_t sdFlushFile(FileStream *f) { return is_open(f) ? -flush_image(f->im) : -1; }
cell_t sdCloseFile(FileStream *f)
{
	struct ex_file **pf; struct image *im, **p; int e;
	if (!is_open(f)) return -1;
	for (pf = &files; *pf != f; pf = &(*pf)->next) ;
	*pf = f->next;
	im = f->im;
	free(f);
	if (--im->users) return 0;
	e = flush_image(im);
	for (p = &images; *p != im; p = &(*p)->next) ;
	*p = im->next;
	free(im->data);
	free(im);
	return -e;
}
void ex_close_files(void) { while (files) sdCloseFile(files); }
cell_t sdDeleteFile(const char *name)
{
	char path[sizeof DIR + MAXNAME];
	if (!path_of(path, name) || find_image(path) || !card_has(path)) return -1;
	return sys_delete(path) < 0 ? -1 : 0;
}
cell_t sdRenameFile(const char *from, const char *to)
{
	char a[sizeof DIR + MAXNAME], b[sizeof DIR + MAXNAME]; u8 *data; size_t n; int e;
	if (!path_of(a, from) || !path_of(b, to) || find_image(a) || same(a, b) || card_has(b) || card_read(a, &data, &n)) return -1;
	e = card_put(b, data, n);                               /* a copy that has been checked, then the old one goes */
	free(data);
	return e || sys_delete(a) < 0 ? -1 : 0;
}

/* ---- EDIT, LIST and FILES ---- */
int ex_read_file(const char *name, char **data, int *size)
{
	char path[sizeof DIR + MAXNAME]; size_t n; int e;
	if (!path_of(path, name)) return E_NAME;
	if (find_image(path)) return E_BUSY;
	if (!(e = card_read(path, (u8 **)data, &n))) *size = (int)n;
	return e == E_NOTFOUND ? -1 : e;
}
int ex_write_file(const char *name, const char *data, int size)
{
	char path[sizeof DIR + MAXNAME];
	if (!path_of(path, name) || same(path, TMP)) return E_NAME;
	return find_image(path) ? E_BUSY : card_write(path, (const u8 *)data, (size_t)size);
}
int ex_list(const char *name)
{
	FileStream *f = sdOpenFile(name, "r"); int c, last = 0;
	if (!f) return -1;
	while (!ex_stop && (c = sdInputChar(f)) >= 0) {
		if (c != '\r' && !(c == '\n' && last == '\r')) ioEmit((char)c);
		else if (c == '\r') ioEmit('\n');
		last = c;
		if (c == '\n' || c == '\r') ex_key_ready();       /* looks at the keys and the screen */
	}
	sdCloseFile(f);
	return 0;
}
static int order(const char *a, const char *b)
{
	while (*a && up(*a) == up(*b)) a++, b++;
	return up(*a) - up(*b);
}
void ex_files(void)
{
	char name[300], *p, *list = 0; int h = -1, r, count = 0; u32 attr = 0; size_t n = 0, room = 0;
	for (r = sys_findfirst(DIR "*.*", &h, name, &attr); r == 0; r = sys_findnext(h, name, &attr)) {
		size_t len = strlen(name) + 1;
		if ((attr & 0x10) || name[0] == '.' || name[0] == '_') continue;                /* folders, what a Mac leaves */
		if (n + len + 1 > room) {
			room = room * 2 + len + 512;
			if (!(p = realloc(list, room))) break;
			list = p;
		}
		for (p = list; p < list + n && order(p, name) < 0; p += strlen(p) + 1) ;        /* the card's order is random: sort */
		memmove(p + len, p, (size_t)(list + n - p));
		memcpy(p, name, len);
		n += len;
		count++;
	}
	if (h >= 0) sys_findclose(h);
	ioEmit('\n');
	for (p = list; count--; p += strlen(p) + 1) {
		int len = (int)strlen(p), to = (len / 16 + 1) * 16;
		if (gCurrentTask->td_OUT + to > 80) ioEmit('\n');
		ioType(p, len);
		if (gCurrentTask->td_OUT + to - len < 80) while (len++ < to) ioEmit(' ');
	}
	if (!n) pfMessage("No files, or no \\FORTH\\ folder on the card.");
	ioEmit('\n');
	free(list);
}
