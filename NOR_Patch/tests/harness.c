/* PC test harness for updadn/nor_patch.c: simulated BIOS SD/FAT calls on a card image
 * and a simulated NOR chip (erase -> 0xFF, program = AND, like real NOR).
 * Build: make test [DRYRUN=1]
 * Run:   tests/harness <nor-image> <fat-card-image> <PATCH.BIN> <PATCHLOG.BIN first 512 B> [out-nor]
 * SIM_FAIL_PROGRAM=n[,m[,k]] makes the n-th (m-th, k-th) word program fail (tests the retry/restore path). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
unsigned char host_nor[0x02000000];
volatile unsigned char sim_powered, sim_type = 2, sim_rtc;
volatile unsigned short sim_info1 = 0x20, sim_keys[8];
static FILE *img; static long img_sectors; static unsigned char logfirst[512];
static unsigned char *patch; static long patch_len, patch_pos; static int cur = 0;
static long writes, reads, erases, programs, fail_at = -1, fail_at2 = -1, fail_at3 = -1; static unsigned int erased_lo = ~0u, erased_hi;
static const char *out_nor;
void sim_init(void) { sim_powered = 1; }
int sim_open(const char *p, int f) {
	if (f == 0 && getenv("SIM_NOCD")) return -37;
	if (!strcmp(p, "PATCH.BIN") && patch) { patch_pos = 0; cur = 1; return 3; }
	if (!strcmp(p, "PATCHLOG.BIN")) { cur = 2; return 4; }
	return -2; }
int sim_close(int fd) { (void)fd; return 0; }
int sim_read(int fd, void *b, int n) {
	(void)fd;
	if (cur == 2) { memcpy(b, logfirst, n > 512 ? 512 : n); return n > 512 ? 512 : n; }
	if (patch_pos + n > patch_len) n = (int)(patch_len - patch_pos);
	memcpy(b, patch + patch_pos, n); patch_pos += n; sim_keys[3] = 0x40; return n; }
int sim_sd_read(unsigned int lba, unsigned int n, void *b) {
	reads++; if (reads % 16 == 0) sim_rtc++;
	if ((long)(lba + n) > img_sectors) return 0xc9;
	fseek(img, (long)lba * 512, SEEK_SET); return fread(b, 512, n, img) == n ? 0 : 0xc9; }
int sim_sd_write(unsigned int lba, unsigned int n, const void *b) {
	writes += n; sim_rtc++;
	if ((long)(lba + n) > img_sectors) return 0xc9;
	fseek(img, (long)lba * 512, SEEK_SET); return fwrite(b, 512, n, img) == n ? 0 : 0xc9; }
int host_erase(unsigned int off, unsigned int n) {
	erases++; if (off < erased_lo) erased_lo = off; if (off + n > erased_hi) erased_hi = off + n;
	memset(host_nor + off, 0xff, n); return 0; }
int host_program16(unsigned int off, unsigned short v) {
	programs++;
	if (off < erased_lo || off >= erased_hi) { printf("[host: PROGRAM OUTSIDE ERASED SECTOR at %x]\n", off); exit(2); }
	if (programs == fail_at || programs == fail_at2 || programs == fail_at3) return -1;
	host_nor[off] &= v >> 8; host_nor[off + 1] &= v & 0xff; return 0; }
void host_hang(const char *log, unsigned int len) {
	fwrite(log, 1, len, stdout);
	printf("[host: %ld SD sectors written, %ld erases (range %x-%x), %ld word programs]\n",
	       writes, erases, erases ? erased_lo : 0, erases ? erased_hi : 0, programs);
	if (out_nor) { FILE *f = fopen(out_nor, "wb"); fwrite(host_nor, 1, sizeof host_nor, f); fclose(f); }
	fclose(img); exit(0); }
int payload_main(void);
int main(int argc, char **argv) {
	FILE *f = fopen(argv[1], "rb"); if (fread(host_nor, 1, sizeof host_nor, f) != sizeof host_nor) return 1; fclose(f);
	img = fopen(argv[2], "r+b"); fseek(img, 0, SEEK_END); img_sectors = ftell(img) / 512;
	if (argc > 3 && strcmp(argv[3], "-")) { f = fopen(argv[3], "rb"); fseek(f, 0, SEEK_END); patch_len = ftell(f); rewind(f);
		patch = malloc(patch_len); if (fread(patch, 1, patch_len, f) != (size_t)patch_len) return 1; fclose(f); }
	if (argc > 4) { f = fopen(argv[4], "rb"); if (fread(logfirst, 1, 512, f) != 512) return 1; fclose(f); }
	if (argc > 5) out_nor = argv[5];
	if (getenv("SIM_FAIL_PROGRAM")) sscanf(getenv("SIM_FAIL_PROGRAM"), "%ld,%ld,%ld", &fail_at, &fail_at2, &fail_at3);
	payload_main(); return 0; }
int sim_mount(int d) { (void)d; return 1; }
int sim_fat_open(const char *p, int m, int fl) { (void)m; (void)fl; return sim_open(p, 1); }
volatile unsigned char *host_rtc(void) { static long c; if (++c % 1000 == 0) sim_rtc++; return &sim_rtc; }
