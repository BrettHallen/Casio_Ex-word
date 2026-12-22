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
#define bios_lcd_text(x, y, s) 0
#define bios_lcd_refresh(x) ((void)0)
#define bios_key_yaku() 0
#define BIOS_SD_POWERED sim_powered
#define SD_INFO1 sim_info1
#define main payload_main
#define HANG() host_hang(logbuf, loglen)
int sim_mount(int);
int sim_fat_open(const char *, int, int);
#define bios_mount sim_mount
#define bios_fat_open sim_fat_open
