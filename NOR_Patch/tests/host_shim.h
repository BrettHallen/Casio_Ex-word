#include <stdint.h>
extern unsigned char host_nor[];
#define NOR_BASE ((uptr)host_nor)
void sim_init(void);
int sim_open(const char *, int);
int sim_close(int);
int sim_read(int, void *, int);
int sim_sd_read(unsigned int, unsigned int, void *);
int sim_sd_write(unsigned int, unsigned int, const void *);
void host_hang(const char *log, unsigned int len);
extern volatile unsigned char sim_powered, sim_type, sim_rtc;
extern volatile unsigned short sim_info1, sim_keys[8];
#define bios_sd_fs_init sim_init
#define bios_open sim_open
#define bios_close sim_close
#define bios_read sim_read
#define bios_sd_read sim_sd_read
#define bios_sd_write sim_sd_write
#define BIOS_SD_POWERED sim_powered
#define BIOS_SD_TYPE sim_type
#define SD_INFO1 sim_info1
volatile unsigned char *host_rtc(void);
#define RSECCNT (host_rtc())
#define KEYSC sim_keys
#define main payload_main
#define HANG() host_hang(logbuf, loglen)
static void lcd_window(unsigned short x, unsigned short y, unsigned short w, unsigned short h) { (void)x; (void)y; (void)w; (void)h; }
static void lcd_word(unsigned short v) { (void)v; }
int sim_mount(int);
int sim_fat_open(const char *, int, int);
#define bios_mount sim_mount
#define bios_fat_open sim_fat_open
int host_erase(unsigned int off, unsigned int n);
int host_program16(unsigned int off, unsigned short v);
