/* card.c - files in \RPN15\ on the SD card. Whole files, read or written from start to end, one open at a time: the plainest way to use the
 * OS's file calls, and the one that is known to work. What has been written is read back and compared. */
#include "ex.h"
#include <string.h>
#define CHUNK 0x4000

u8 card_buf[0x40000];

static const char *path_of(const char *name)
{
	static char p[sizeof DIR + MAXNAME + 8];
	strcpy(p, DIR);
	strncat(p, name, MAXNAME);
	return p;
}
int card_read(const char *name)
{
	int fd = sys_open(path_of(name), 1), n, got, at = 0;
	if (fd < 0) return -1;
	n = sys_get_filesize(fd);
	if (n < 0 || n > (int)sizeof card_buf) n = -1;
	while (at < n) {
		got = sys_read(fd, card_buf + at, n - at > CHUNK ? CHUNK : n - at);
		if (got <= 0) { n = -1; break; }
		at += got;
	}
	sys_close(fd);
	return n;
}
bool card_has(const char *name)
{
	int fd = sys_open(path_of(name), 1);
	if (fd >= 0) sys_close(fd);
	return fd >= 0;
}
static int put(const char *path, const u8 *data, int size)
{
	static u8 back[CHUNK]; int fd, n, at, e = 0;
	sys_delete(path);
	if (sys_create(path, 1) < 0 || (fd = sys_open(path, 2)) < 0) return CARD_MISSING;
	for (at = 0; !e && at < size; at += n) {
		n = size - at > CHUNK ? CHUNK : size - at;
		if (sys_write(fd, data + at, n) != n) e = CARD_FULL;
	}
	sys_close(fd);
	if (e) { sys_delete(path); return e; }
	if ((fd = sys_open(path, 1)) < 0) return CARD_BAD;
	if (sys_get_filesize(fd) != size) e = CARD_BAD;
	for (at = 0; !e && at < size; at += n) {
		n = size - at > CHUNK ? CHUNK : size - at;
		if (sys_read(fd, back, n) != n || memcmp(back, data + at, (size_t)n)) e = CARD_BAD;
	}
	sys_close(fd);
	return e;
}
/* never leaves you with neither version: the new one goes to SAVE.TMP first, and that stays if the real file can't be written */
int card_write(const char *name, const void *data, int size)
{
	int e; bool old = card_has(name);
	if (old && (e = put(DIR "SAVE.TMP", data, size))) return e;
	if ((e = put(path_of(name), data, size))) return e;
	if (old) sys_delete(DIR "SAVE.TMP");
	return CARD_OK;
}
static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int order(const char *a, const char *b) { while (*a && up(*a) == up(*b)) a++, b++; return up(*a) - up(*b); }
int card_list(char names[][MAXNAME + 1], int max)
{
	char name[300]; int h = -1, r, n = 0, i; u32 attr = 0; size_t len;
	for (r = sys_findfirst(DIR "*.*", &h, name, &attr); r == 0; r = sys_findnext(h, name, &attr)) {
		len = strlen(name);
		if ((attr & 0x10) || name[0] == '.' || name[0] == '_' || len < 5 || len > MAXNAME || n == max) continue;
		if (order(name + len - 4, m16 ? ".16C" : ".15C") && order(name + len - 4, ".TXT")) continue;
		for (i = n; i > 0 && order(names[i - 1], name) > 0; i--) memcpy(names[i], names[i - 1], MAXNAME + 1);
		strcpy(names[i], name);
		n++;
	}
	if (h >= 0) sys_findclose(h);
	return n;
}
