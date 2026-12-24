/* ex_card.c - programs and data files, in \BASIC\ on the SD card.
 *
 * The OS's file calls are used in the plainest way that is known to work: whole files, read or written from start to end, one
 * open at a time. An open data file is a copy in memory that goes back to the card when BASIC closes it.
 * SAVE never leaves you with neither version: it first writes the new one to SAVE.TMP and checks it, then replaces the old file,
 * checks that too, and only then deletes SAVE.TMP. */
#include "ex.h"
#include <stdlib.h>
#include <string.h>

#define DIR   "\\\\crd0\\BASIC\\"
#define TMP   DIR "SAVE.TMP"
#define CHUNK 0x4000
enum { E_NOMEM = 7, E_NOTFOUND = 53, E_OPEN = 55, E_IO = 57, E_FULL = 61, E_NAME = 64, E_NOTREADY = 71 };
#define MAXNAME 64                                      /* longest name, without the folder */

static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static bool same(const char *a, const char *b)
{
	for (; up(*a) == up(*b); a++, b++) if (!*a) return true;
	return false;
}
/* A name as BASIC has it -> the path. No folders, no drives. A dot at the end means "no extension", as on a PC */
static bool path_of(char *to, const char *name)
{
	size_t n = strlen(name);
	if (n && name[n - 1] == '.') n--;
	if (!n || n > MAXNAME || strchr("._", name[0])) return false;
	for (size_t i = 0; i < n; i++) if ((u8)name[i] <= ' ' || (u8)name[i] > 126 || strchr("\\/:\"<>|*?,;=", name[i])) return false;
	strcpy(to, DIR);
	memcpy(to + sizeof DIR - 1, name, n);
	to[sizeof DIR - 1 + n] = 0;
	return true;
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
	if (sys_create(path, 1) < 0 || (fd = sys_open(path, 2)) < 0) return E_NOTREADY;      /* no card, or no BASIC folder */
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

/* ---- data files ---- */
struct image { struct image *next; char path[sizeof DIR + MAXNAME]; u8 *data; size_t size, room; int users; bool changed; };
struct hal_file { struct image *im; };
static struct image *images;

static struct image *find_image(const char *path)
{
	struct image *i;
	for (i = images; i && !same(i->path, path); i = i->next) ;
	return i;
}
static bool make_room(struct image *im, size_t n)
{
	size_t room = im->room ? im->room : 512; u8 *p;
	if (n <= im->room) return true;
	while (room < n) room *= 2;
	if (!(p = realloc(im->data, room))) return false;
	im->data = p; im->room = room;
	return true;
}
int hal_open(const char *name, int how, hal_file **to, uint64_t *size)
{
	char path[sizeof DIR + MAXNAME]; struct image *im; hal_file *f; int e = 0;
	if (!path_of(path, name)) return E_NAME;
	im = find_image(path);
	if (im && (how == HAL_CREATE || how == HAL_APPEND)) return E_OPEN;
	if (!(f = malloc(sizeof *f))) return E_NOMEM;
	if (!im) {
		if (!(im = calloc(1, sizeof *im))) { free(f); return E_NOMEM; }
		strcpy(im->path, path);
		if (how != HAL_CREATE) {
			e = card_read(path, &im->data, &im->size);
			if (!e) im->room = im->size + 1;
		}
		/* a new file goes on the card at once, so that a missing card or folder is noticed here and not at CLOSE */
		if (how == HAL_CREATE || (e == E_NOTFOUND && how != HAL_READ)) e = card_put(path, 0, 0);
		if (e) { free(im); free(f); return e; }
		im->next = images; images = im;
	}
	im->users++;
	f->im = im;
	*size = im->size;
	*to = f;
	return 0;
}
int hal_read(hal_file *f, uint64_t at, void *to, unsigned n, unsigned *got)
{
	struct image *im = f->im;
	*got = at >= im->size ? 0 : im->size - at < n ? (unsigned)(im->size - at) : n;
	memcpy(to, im->data + at, *got);
	return 0;
}
int hal_write(hal_file *f, uint64_t at, const void *from, unsigned n)
{
	struct image *im = f->im;
	if (at + n > 0x200000 || !make_room(im, (size_t)at + n)) return E_FULL;
	if (at > im->size) memset(im->data + im->size, 0, (size_t)at - im->size);
	memcpy(im->data + at, from, n);
	if (at + n > im->size) im->size = (size_t)at + n;
	im->changed = true;
	return 0;
}
int hal_close(hal_file *f, int64_t cut)
{
	struct image *im = f->im, **p; int e = 0;
	free(f);
	if (cut >= 0 && (size_t)cut < im->size) { im->size = (size_t)cut; im->changed = true; }
	if (--im->users) return 0;
	if (im->changed) e = card_write(im->path, im->data, im->size);
	for (p = &images; *p != im; p = &(*p)->next) ;
	*p = im->next;
	free(im->data);
	free(im);
	return e;
}

/* ---- programs ---- */
int hal_load(const char *name, uint8_t **data, size_t *size)
{
	char path[sizeof DIR + MAXNAME];
	return path_of(path, name) ? card_read(path, data, size) : E_NAME;
}
void hal_free(void *p) { free(p); }
int hal_save(const char *name, const uint8_t *data, size_t size)
{
	char path[sizeof DIR + MAXNAME];
	if (!path_of(path, name) || same(path, TMP)) return E_NAME;
	return find_image(path) ? E_OPEN : card_write(path, data, size);
}

/* ---- FILES, KILL, NAME ---- */
static int order(const char *a, const char *b)
{
	while (*a && up(*a) == up(*b)) a++, b++;
	return up(*a) - up(*b);
}
static bool match(const char *p, const char *s)
{
	for (; *p; p++, s++) {
		if (*p == '*') { do if (match(p + 1, s)) return true; while (*s++); return false; }
		if (!*s || (*p != '?' && up(*p) != up(*s))) return false;
	}
	return !*s;
}
static bool fits(const char *pattern, const char *name)
{
	size_t n = strlen(pattern);
	if (!strcmp(pattern, "*.*") || match(pattern, name)) return true;
	return n > 1 && pattern[n - 1] == '.' && strlen(name) == n - 1 && !strncmp(pattern, name, n - 1);      /* "X." = X without extension */
}
int hal_find(const char *pattern, const char **names)
{
	static char *list;                     /* kept until the next call */
	char name[300], *p; int h = -1, r; u32 attr = 0; size_t n = 0, room = 0;
	if (strpbrk(pattern, "\\/:")) return E_NAME;
	free(list); list = 0;
	for (r = sys_findfirst(DIR "*.*", &h, name, &attr); r == 0; r = sys_findnext(h, name, &attr)) {
		size_t len = strlen(name) + 1;
		if ((attr & 0x10) || name[0] == '.' || name[0] == '_' || !fits(pattern, name)) continue;      /* folders, what a Mac leaves */
		if (n + len + 1 > room) {
			room = room * 2 + len + 512;
			if (!(p = realloc(list, room))) { sys_findclose(h); return E_NOMEM; }
			list = p;
		}
		for (p = list; p < list + n && order(p, name) < 0; p += strlen(p) + 1) ;        /* the card's order is random: sort */
		memmove(p + len, p, (size_t)(list + n - p));
		memcpy(p, name, len);
		n += len;
	}
	if (h >= 0) sys_findclose(h);
	if (!n) return E_NOTFOUND;
	list[n] = 0;
	*names = list;
	return 0;
}
int hal_exists(const char *name)
{
	char path[sizeof DIR + MAXNAME];
	if (!path_of(path, name)) return E_NAME;
	return !card_has(path) ? E_NOTFOUND : find_image(path) ? E_OPEN : 0;
}
int hal_delete(const char *pattern)
{
	const char *all, *p; char path[sizeof DIR + MAXNAME]; int pass, e = hal_find(pattern, &all);
	for (pass = 0; !e && pass < 2; pass++)  /* first see that none of them is open */
		for (p = all; !e && *p; p += strlen(p) + 1) {
			if (strlen(p) > MAXNAME) { e = E_NAME; break; }
			strcat(strcpy(path, DIR), p);
			if (!pass) e = find_image(path) ? E_OPEN : 0;
			else if (sys_delete(path) < 0) e = E_IO;
		}
	return e;
}
int hal_rename(const char *from, const char *to)
{
	char a[sizeof DIR + MAXNAME], b[sizeof DIR + MAXNAME]; u8 *data; size_t n; int e;
	if (!path_of(a, from) || !path_of(b, to)) return E_NAME;
	if (same(a, b) || card_has(b)) return 58;               /* File already exists */
	if ((e = card_read(a, &data, &n))) return e;
	e = card_put(b, data, n);                               /* a copy that has been checked, then the old one goes */
	free(data);
	if (!e && sys_delete(a) < 0) e = E_IO;
	return e;
}

/* ---- no printer, no serial port: "Device Unavailable" ---- */
int hal_print(int u, int c) { (void)u; (void)c; return 68; }
void hal_print_flush(void) {}
int hal_com_open(int u, const struct hal_port *p) { (void)u; (void)p; return 68; }
int hal_com_get(int u, int *c) { (void)u; *c = -1; return 57; }
int hal_com_put(int u, int c) { (void)u; (void)c; return 57; }
int hal_com_flush(int u) { (void)u; return 0; }
int hal_com_state(int u, unsigned *n, unsigned *r) { (void)u; *n = *r = 0; return 0; }
int hal_com_close(int u) { (void)u; return 0; }
