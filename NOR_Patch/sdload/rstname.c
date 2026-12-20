/* RSTNAME: restore \\drv0\sys_bak\sysram.dat from the backup NAMESET saved at \\crd0\SYSRAM.BAK.
 * Safety companion to NAMESET. Reads SYSRAM.BAK, checks it looks like a valid sysram image, then
 * delete+create+writes sysram.dat (in-place overwrite does not commit on this unit). Read-only to the card. */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
#define SZ   2048
#define NOFF 0x24
#define NLEN 26
#define BUF ((unsigned char *)0x74005000)
#define CHK ((unsigned char *)0x74006000)
static const char *SYS = "\\\\drv0\\sys_bak\\sysram.dat", *BAK = "\\\\crd0\\SYSRAM.BAK";
static int rd(const char *p, unsigned char *b){int fd=sys_open(p,1),n;if(fd<0)return fd;n=sys_read(fd,b,SZ);sys_close(fd);return n;}
static int wrfresh(const char *p, const unsigned char *b){int fd,n;sys_delete(p);if(sys_create(p,1)<0)return -1;fd=sys_open(p,2);if(fd<0)return -2;n=sys_write(fd,b,SZ);sys_close(fd);return n;}
static int same(const unsigned char *a,const unsigned char *b){int i;for(i=0;i<SZ;i++)if(a[i]!=b[i])return 0;return 1;}
static int layout_ok(const unsigned char *b){const char *m="_FLASH_IS_ALIVE_";int i;for(i=0;m[i];i++)if(b[0x0a+i]!=(unsigned char)m[i])return 0;for(i=0;i<NLEN;i++)if(b[NOFF+i]<0x20||b[NOFF+i]>0x7e)return 0;return 1;}
static void show(cur *c,const char *t,const unsigned char *b){char s[NLEN+1];int i;for(i=0;i<NLEN;i++)s[i]=(char)b[NOFF+i];s[NLEN]=0;puts_(c,t,0xffff);puts_(c,"\"",0x07ff);puts_(c,s,0x07ff);puts_(c,"\"",0x07ff);nl(c);}
static int fail(cur *c,const char *m){nl(c);puts_(c,m,0xf800);nl(c);return 0;}
static int run(cur *c)
{
	int n;
	n=rd(BAK,BUF);
	if(n!=SZ||!layout_ok(BUF))return fail(c,"No valid \\\\crd0\\SYSRAM.BAK. Nothing changed.");
	show(c,"Restoring name: ",BUF);
	n=wrfresh(SYS,BUF);
	if(n!=SZ){nl(c);puts_(c,"Write returned ",0xf800);hex(c,(u32)n);nl(c);}
	if(rd(SYS,CHK)!=SZ||!same(BUF,CHK))return fail(c,"Restore didn't stick. Try again.");
	show(c,"sysram.dat now: ",CHK);
	nl(c);puts_(c,"Restored, verified. Power off and on to check.",0x07e0);nl(c);
	return 1;
}
int entry(u32 *a,u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a,u32 d){cur cc;(void)a;(void)d;fill(0,0,528,320,0);cc.x=cc.y=0;
	puts_(&cc,"RSTNAME - restore sysram.dat from SYSRAM.BAK",0xffe0);nl(&cc);nl(&cc);
	run(&cc);nl(&cc);puts_(&cc,"Press YAKU/KETTEI to return (or 60 s)",0xffe0);wait_key(60);return -2;}
