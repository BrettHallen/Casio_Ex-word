/* PC test harness for updadn/nor_sd_dump.c (simulated BIOS SD calls on a card image).
 * Build: gcc -O1 -fno-builtin -DHOSTTEST -Itests -o h tests/harness.c updadn/nor_sd_dump.c
 * Run:   ./h <nor-image> <fat-card-image> <placeholder-copy>   (see README) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
unsigned char host_nor[0x02000000];
volatile unsigned char sim_powered, sim_type = 2, sim_rtc;
volatile unsigned short sim_info1 = 0x20, sim_keys[8];
static FILE *img; static long img_sectors; static unsigned char first[512]; static int have_first;
static long writes, reads;
void sim_init(void) { sim_powered = 1; }
int sim_open(const char *p, int f) { if (f == 0 && getenv("SIM_NOCD")) return -37; return (!strcmp(p, "FLASHID.BIN") && have_first) ? 3 : -2; }
int sim_close(int fd) { (void)fd; return 0; }
int sim_read(int fd, void *b, int n) { (void)fd; if (n > 512) n = 512; memcpy(b, first, n); return n; }
int sim_sd_read(unsigned int lba, unsigned int n, void *b) {
	reads++; if (reads % 64 == 0) sim_rtc++;
	if ((long)(lba + n) > img_sectors) return 0xc9;
	fseek(img, (long)lba * 512, SEEK_SET); return fread(b, 512, n, img) == n ? 0 : 0xc9; }
int sim_sd_write(unsigned int lba, unsigned int n, const void *b) {
	writes += n;
	if ((long)(lba + n) > img_sectors) return 0xc9;
	fseek(img, (long)lba * 512, SEEK_SET); return fwrite(b, 512, n, img) == n ? 0 : 0xc9; }
void host_hang(const char *log, unsigned int len) {
	fwrite(log, 1, len, stdout); printf("[host: %ld sectors written]\n", writes); fclose(img); exit(0); }
int payload_main(void);
int main(int argc, char **argv) {
	FILE *f = fopen(argv[1], "rb"); fread(host_nor, 1, sizeof host_nor, f); fclose(f);
	img = fopen(argv[2], "r+b"); fseek(img, 0, SEEK_END); img_sectors = ftell(img) / 512;
	if (argc > 3) { f = fopen(argv[3], "rb"); if (f) { have_first = fread(first, 1, 512, f) == 512; fclose(f); } }
	payload_main(); return 0; }
int sim_mount(int d) { (void)d; return 1; }
int sim_fat_open(const char *p, int m, int f) { (void)m; (void)f; return sim_open(p, 1); }
/* fake S29GL256P answers for the probe's query */
void host_flash_query(void *qv, unsigned int n) {
	unsigned short *w = qv; unsigned int i;
	static const unsigned char cfi[0x50] = { [0x10]='Q',[0x11]='R',[0x12]='Y',[0x13]=2,[0x15]=0x40,
		[0x1b]=0x27,[0x1c]=0x36,[0x1f]=6,[0x20]=6,[0x21]=9,[0x22]=0x13,[0x27]=0x19,[0x28]=2,[0x2a]=5,
		[0x2c]=1,[0x2d]=0xff,[0x2e]=0,[0x2f]=0,[0x30]=2 };
	memset(qv, 0, n);
	for (i = 0; i < 16; i++) { w[i] = host_nor[i*2] << 8 | host_nor[i*2+1]; w[136+i] = w[i]; }
	w[16] = 0x0001; w[17] = 0x227e; w[16+14] = 0x2222; w[16+15] = 0x2201;
	w[32] = 0x0001; w[33] = 0x227e;
	for (i = 0; i < 0x50; i++) w[48+8+i] = cfi[i];
	for (i = 0; i < 16; i++) { w[152+i] = 0x1234; w[168+i] = 0x1234; }
}
