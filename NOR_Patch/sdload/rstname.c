/* RSTNAME v4: undo NAMESET. Takes the old name from \\crd0\FUNCSET.BAK (owner record, name at +0x4C) or, if that
 * is missing, \\crd0\SYSRAM.BAK (name at +0x24), puts it back into both RAM copies (owner record 0x8C0F8F78 and
 * settings block 0x8C000024), then saves funcset.dat and sysram.dat with the OS's own routines (see ossave.h), as
 * the settings menu does. The password at 0x8C0F8F93 and everything else are left as they are. drv0 is never
 * written directly. */
#include "lcd.h"
#include "ossave.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int);
#define SZ   2048
#define NOFF 0x24
#define NLEN 26
#define BUF ((unsigned char *)0x74005000)
#define CHK ((unsigned char *)0x74006000)
#define FSZ  0xBC
#define FNOFF 0x4C
static const char *FUN = "\\\\drv0\\data\\funcset.dat", *FBAK = "\\\\crd0\\FUNCSET.BAK";
#define RNAME ((volatile unsigned char *)0x8C000024)
#define RDISP ((volatile unsigned char *)0x8C0F8F78)
static const char *SYS = "\\\\drv0\\sys_bak\\sysram.dat", *BAK = "\\\\crd0\\SYSRAM.BAK";
static int rdn(const char *p, unsigned char *b,int sz){int fd=sys_open(p,1),n;if(fd<0)return fd;n=sys_read(fd,b,sz);sys_close(fd);return n;}
static int rd(const char *p, unsigned char *b){return rdn(p,b,SZ);}
static int printable(const unsigned char *b){int i;for(i=0;i<NLEN;i++)if(b[i]<0x20||b[i]>0x7e)return 0;return 1;}
static int layout_ok(const unsigned char *b){const char *m="_FLASH_IS_ALIVE_";int i;for(i=0;m[i];i++)if(b[0x0a+i]!=(unsigned char)m[i])return 0;for(i=0;i<NLEN;i++)if(b[NOFF+i]<0x20||b[NOFF+i]>0x7e)return 0;return 1;}
static void show(cur *c,const char *t,const volatile unsigned char *b){char s[NLEN+1];int i;for(i=0;i<NLEN;i++)s[i]=(char)b[i];s[NLEN]=0;puts_(c,t,0xffff);puts_(c,"\"",0x07ff);puts_(c,s,0x07ff);puts_(c,"\"",0x07ff);nl(c);}
static int fail(cur *c,const char *m){nl(c);puts_(c,m,0xf800);nl(c);return 0;}
static int run(cur *c)
{
	int n,i,rc; const unsigned char *old;
	if(!os_save_known()||!funcset_known())return fail(c,"Unknown firmware (not CY104 OS 01.01). Nothing changed.");
	if(rdn(FBAK,BUF,FSZ)==FSZ&&printable(BUF+FNOFF)){old=BUF+FNOFF;puts_(c,"Using \\\\crd0\\FUNCSET.BAK",0xffff);nl(c);}
	else{n=rd(BAK,BUF);
	 if(n!=SZ||!layout_ok(BUF))return fail(c,"No valid FUNCSET.BAK or SYSRAM.BAK. Nothing changed.");
	 old=BUF+NOFF;puts_(c,"Using \\\\crd0\\SYSRAM.BAK",0xffff);nl(c);}
	for(i=0;i<NLEN;i++)CHK[0x800+i]=old[i];
	old=CHK+0x800;
	show(c,"Current (menu):  ",RDISP);
	show(c,"Restoring name:  ",old);
	if(!os_save_ready())return fail(c,"OS says settings can't be saved now. Nothing changed.");
	for(i=0;i<NLEN;i++){RNAME[i]=old[i];RDISP[i]=old[i];}
	rc=os_save_funcset();
	if(rc!=0){nl(c);puts_(c,"funcset.dat save failed ",0xf800);hex(c,(u32)rc);nl(c);return 0;}
	if(rdn(FUN,CHK,FSZ)!=FSZ)return fail(c,"Saved, but funcset.dat re-read failed.");
	show(c,"funcset.dat:     ",CHK+FNOFF);
	for(i=0;i<NLEN;i++)if(CHK[FNOFF+i]!=old[i])return fail(c,"funcset.dat doesn't show the restored name.");
	rc=os_save_sysram();
	if(rc!=0){nl(c);puts_(c,"OS save failed: ",0xf800);puts_(c,os_save_err(rc),0xf800);puts_(c," ",0);hex(c,(u32)rc);nl(c);
		puts_(c,"Name restored until the batteries come out.",0xffe0);nl(c);return 0;}
	if(rd(SYS,CHK)!=SZ)return fail(c,"Saved, but sysram.dat re-read failed.");
	show(c,"sysram.dat now:  ",CHK+NOFF);
	for(i=0;i<NLEN;i++)if(CHK[NOFF+i]!=old[i])return fail(c,"sysram.dat doesn't show the restored name.");
	nl(c);puts_(c,"Restored and saved the way the settings menu does.",0x07e0);nl(c);
	return 1;
}
int entry(u32 *a,u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a,u32 d){cur cc;(void)a;(void)d;fill(0,0,528,320,0);cc.x=cc.y=0;
	puts_(&cc,"RSTNAME v4 - restore owner name from backup",0xffe0);nl(&cc);nl(&cc);
	run(&cc);nl(&cc);puts_(&cc,"Press YAKU/KETTEI to return (or 60 s)",0xffe0);wait_key(60);return -2;}
