/* NAMESET v4: set the owner name without the on-device keyboard (the XD-A4800 has no space key in name entry).
 * The name the menu and See You screen show lives in the owner record at RAM 0x8C0F8F78 (26 bytes), part of
 * \\drv0\data\funcset.dat (0xBC bytes at 0x8C0F8F2C), which a cold boot (batteries out) reloads. A second copy
 * sits in the live settings block at 0x8C000024 (\\drv0\sys_bak\sysram.dat). This tool:
 *   1) reads the new name from \\crd0\OWNER.TXT (first line, up to 26 chars; spaces allowed),
 *   2) backs up sysram.dat to \\crd0\SYSRAM.BAK and funcset.dat to \\crd0\FUNCSET.BAK (drv0 only read here),
 *   3) writes the name into both RAM copies (immediate change),
 *   4) saves funcset.dat and sysram.dat with the OS's own routines (see ossave.h), the calls the 設定 menu makes.
 * v2 wrote sysram.dat itself (never synced); v3 saved sysram.dat properly but not funcset.dat. Both reverted to the
 * menu-set name after a battery swap.
 * The password at 0x8C0F8F93 and the flag bytes after the name field are NOT touched (26 bytes only). */
#include "lcd.h"
#include "ossave.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
#define SZ    2048
#define NOFF  0x24
#define NLEN  26
#define ORG ((unsigned char *)0x74005800)
#define CHK ((unsigned char *)0x74006000)
#define RNAME ((volatile unsigned char *)0x8C000024)   /* live settings block (saved to sysram.dat) */
#define RDISP ((volatile unsigned char *)0x8C0F8F78)   /* display copy (menu / See You screen) */
static const char *SYS = "\\\\drv0\\sys_bak\\sysram.dat", *BAK = "\\\\crd0\\SYSRAM.BAK";
#define FSZ  0xBC
#define FNOFF 0x4C
#define FORG ((unsigned char *)0x74006800)
static const char *FUN = "\\\\drv0\\data\\funcset.dat", *FBAK = "\\\\crd0\\FUNCSET.BAK";
static int rdn(const char *p, unsigned char *b,int sz){int fd=sys_open(p,1),n;if(fd<0)return fd;n=sys_read(fd,b,sz);sys_close(fd);return n;}
static int rd(const char *p, unsigned char *b){return rdn(p,b,SZ);}
/* SD card only: \\crd0 is plain FAT and a fresh create+write commits there */
static int wrfreshn(const char *p, const unsigned char *b,int sz){int fd,n;sys_delete(p);if(sys_create(p,1)<0)return -1;fd=sys_open(p,2);if(fd<0)return -2;n=sys_write(fd,b,sz);sys_close(fd);return n;}
static int wrfresh(const char *p, const unsigned char *b){return wrfreshn(p,b,SZ);}
static int samen(const unsigned char *a,const unsigned char *b,int sz){int i;for(i=0;i<sz;i++)if(a[i]!=b[i])return 0;return 1;}
static int same(const unsigned char *a,const unsigned char *b){return samen(a,b,SZ);}
static int layout_ok(const unsigned char *b){const char *m="_FLASH_IS_ALIVE_";int i;for(i=0;m[i];i++)if(b[0x0a+i]!=(unsigned char)m[i])return 0;for(i=0;i<NLEN;i++)if(b[NOFF+i]<0x20||b[NOFF+i]>0x7e)return 0;return 1;}
static void show(cur *c,const char *t,const volatile unsigned char *b){char s[NLEN+1];int i;for(i=0;i<NLEN;i++)s[i]=(char)b[i];s[NLEN]=0;puts_(c,t,0xffff);puts_(c,"\"",0x07ff);puts_(c,s,0x07ff);puts_(c,"\"",0x07ff);nl(c);}
static int fail(cur *c,const char *m){nl(c);puts_(c,m,0xf800);nl(c);return 0;}

static int run(cur *c)
{
	char name[NLEN]; const char *def="Clueless Engineer"; int n,i,rc;

	if(!os_save_known()||!funcset_known())return fail(c,"Unknown firmware (not CY104 OS 01.01). Nothing changed.");
	show(c,"Current (menu):",RDISP);

	/* new name from OWNER.TXT (spaces kept), else default */
	for(i=0;i<NLEN;i++)name[i]=' ';
	{int fd=sys_open("\\\\crd0\\OWNER.TXT",1);
	 if(fd>=0){char t[NLEN];int k=sys_read(fd,t,NLEN);sys_close(fd);for(i=0;i<k&&t[i]!='\r'&&t[i]!='\n';i++)name[i]=(t[i]>=0x20&&t[i]<=0x7e)?t[i]:' ';}
	 else for(i=0;def[i]&&i<NLEN;i++)name[i]=def[i];}

	/* (1) back up the saved settings file to the card before anything changes */
	n=rd(SYS,ORG);
	if(n!=SZ||!layout_ok(ORG))return fail(c,"sysram.dat unreadable. Nothing changed.");
	if(wrfresh(BAK,ORG)!=SZ||rd(BAK,CHK)!=SZ||!same(ORG,CHK))return fail(c,"Backup to card failed. Nothing changed.");
	n=rdn(FUN,FORG,FSZ);
	if(n!=FSZ)return fail(c,"funcset.dat unreadable. Nothing changed.");
	for(i=0;i<NLEN;i++)if(FORG[FNOFF+i]!=RDISP[i])return fail(c,"funcset.dat layout not as expected. Nothing changed.");
	if(wrfreshn(FBAK,FORG,FSZ)!=FSZ||rdn(FBAK,CHK,FSZ)!=FSZ||!samen(FORG,CHK,FSZ))return fail(c,"Backup to card failed. Nothing changed.");
	puts_(c,"Backups: \\\\crd0\\SYSRAM.BAK, FUNCSET.BAK",0x07e0);nl(c);

	/* (2) the OS must be in a state where it would save settings itself */
	if(!os_save_ready())return fail(c,"OS says settings can't be saved now. Nothing changed.");

	/* (3) write RAM: live block + display copy (26 bytes only; password/flags untouched) */
	for(i=0;i<NLEN;i++){RNAME[i]=(unsigned char)name[i];RDISP[i]=(unsigned char)name[i];}
	for(i=0;i<NLEN;i++)if(RNAME[i]!=(unsigned char)name[i])return fail(c,"RAM write didn't verify.");
	show(c,"New (RAM):     ",RNAME);

	/* (4a) owner record -> funcset.dat, the menu's own save call: this is what a cold boot reloads */
	rc=os_save_funcset();
	if(rc!=0){nl(c);puts_(c,"funcset.dat save failed ",0xf800);hex(c,(u32)rc);nl(c);
		puts_(c,"Name is set until the batteries come out.",0xffe0);nl(c);return 0;}
	if(rdn(FUN,CHK,FSZ)!=FSZ)return fail(c,"Saved, but funcset.dat re-read failed.");
	show(c,"funcset.dat:   ",CHK+FNOFF);
	for(i=0;i<NLEN;i++)if(CHK[FNOFF+i]!=(unsigned char)name[i])return fail(c,"funcset.dat doesn't show the new name.");
	/* (4b) settings block -> sysram.dat (second copy at 0x8C000024) */
	rc=os_save_sysram();
	if(rc!=0){nl(c);puts_(c,"OS save failed: ",0xf800);puts_(c,os_save_err(rc),0xf800);puts_(c," ",0);hex(c,(u32)rc);nl(c);
		puts_(c,"Name is set until the batteries come out.",0xffe0);nl(c);return 0;}
	if(rd(SYS,CHK)!=SZ)return fail(c,"Saved, but sysram.dat re-read failed.");
	show(c,"sysram.dat:    ",CHK+NOFF);
	for(i=0;i<NLEN;i++)if(CHK[NOFF+i]!=(unsigned char)name[i])return fail(c,"sysram.dat doesn't show the new name.");
	nl(c);puts_(c,"Saved the way the settings menu does.",0x07e0);nl(c);
	puts_(c,"Should now survive a battery swap.",0x07e0);nl(c);
	return 1;
}
int entry(u32 *a,u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a,u32 d){cur cc;(void)a;(void)d;fill(0,0,528,320,0);cc.x=cc.y=0;
	puts_(&cc,"NAMESET v4 - set owner name (no keyboard)",0xffe0);nl(&cc);nl(&cc);
	run(&cc);nl(&cc);puts_(&cc,"Press YAKU/KETTEI to return (or 60 s)",0xffe0);wait_key(60);return -2;}
