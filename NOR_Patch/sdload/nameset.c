/* NAMESET: set the owner name without the on-device keyboard (the XD-A4800 has no space key in name entry).
 * The name lives in the live settings region in RAM at 0x8C000024 (26-byte field), which is mirrored to the
 * display copy at 0x8C0F8F78 and backed up to \\drv0\sys_bak\sysram.dat. This tool:
 *   1) reads the new name from \\crd0\OWNER.TXT (first line, up to 26 chars; spaces allowed),
 *   2) writes it into RAM 0x8C000024 and the display copy 0x8C0F8F78 (immediate change, no keyboard),
 *   3) rewrites sysram.dat so the change survives a power cycle (backup to \\crd0\SYSRAM.BAK first,
 *      then delete+create+write, because in-place file overwrite does not commit on this unit).
 * The password byte at 0x8C0F8F93 and the flag bytes after the name field are NOT touched (26 bytes only). */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
int sys_get_filesize(int);
#define SZ    2048
#define NOFF  0x24
#define NLEN  26
#define BUF ((unsigned char *)0x74005000)
#define ORG ((unsigned char *)0x74005800)
#define CHK ((unsigned char *)0x74006000)
#define RNAME ((volatile unsigned char *)0x8C000024)   /* persistent settings region (saved to sysram.dat) */
#define RDISP ((volatile unsigned char *)0x8C0F8F78)   /* display copy (menu / See You screen) */
static const char *SYS = "\\\\drv0\\sys_bak\\sysram.dat", *BAK = "\\\\crd0\\SYSRAM.BAK";
static int rd(const char *p, unsigned char *b){int fd=sys_open(p,1),n;if(fd<0)return fd;n=sys_read(fd,b,SZ);sys_close(fd);return n;}
static int wrfresh(const char *p, const unsigned char *b){int fd,n;sys_delete(p);if(sys_create(p,1)<0)return -1;fd=sys_open(p,2);if(fd<0)return -2;n=sys_write(fd,b,SZ);sys_close(fd);return n;}
static int same(const unsigned char *a,const unsigned char *b){int i;for(i=0;i<SZ;i++)if(a[i]!=b[i])return 0;return 1;}
static int layout_ok(const unsigned char *b){const char *m="_FLASH_IS_ALIVE_";int i;for(i=0;m[i];i++)if(b[0x0a+i]!=(unsigned char)m[i])return 0;for(i=0;i<NLEN;i++)if(b[NOFF+i]<0x20||b[NOFF+i]>0x7e)return 0;return 1;}
static void show(cur *c,const char *t,const unsigned char *b,int off){char s[NLEN+1];int i;for(i=0;i<NLEN;i++)s[i]=(char)b[off+i];s[NLEN]=0;puts_(c,t,0xffff);puts_(c,"\"",0x07ff);puts_(c,s,0x07ff);puts_(c,"\"",0x07ff);nl(c);}
static int fail(cur *c,const char *m){nl(c);puts_(c,m,0xf800);nl(c);return 0;}

static int run(cur *c)
{
	char name[NLEN]; const char *def="Clueless Engineer"; int n,i;

	/* current name from the live RAM region */
	for(i=0;i<NLEN;i++)CHK[i]=RNAME[i];
	show(c,"Current (RAM): ",CHK,0);

	/* new name from OWNER.TXT (spaces kept), else default */
	for(i=0;i<NLEN;i++)name[i]=' ';
	{int fd=sys_open("\\\\crd0\\OWNER.TXT",1);
	 if(fd>=0){char t[NLEN];int k=sys_read(fd,t,NLEN);sys_close(fd);for(i=0;i<k&&t[i]!='\r'&&t[i]!='\n';i++)name[i]=(t[i]>=0x20&&t[i]<=0x7e)?t[i]:' ';}
	 else for(i=0;def[i]&&i<NLEN;i++)name[i]=def[i];}

	/* (1) write RAM: persistent region + display copy (26 bytes only; password/flags untouched) */
	for(i=0;i<NLEN;i++){RNAME[i]=(unsigned char)name[i];RDISP[i]=(unsigned char)name[i];}
	for(i=0;i<NLEN;i++)if(RNAME[i]!=(unsigned char)name[i])return fail(c,"RAM write didn't verify. Nothing persisted.");
	for(i=0;i<NLEN;i++)CHK[i]=RNAME[i];
	show(c,"New (RAM):     ",CHK,0);
	puts_(c,"RAM updated (menu/See You screen).",0x07e0);nl(c);

	/* (2) rewrite sysram.dat so it survives power off */
	n=rd(SYS,ORG);
	if(n!=SZ||!layout_ok(ORG)){nl(c);puts_(c,"sysram.dat unreadable - RAM set, but may not persist.",0xffe0);nl(c);return 1;}
	if(wrfresh(BAK,ORG)!=SZ||rd(BAK,CHK)!=SZ||!same(ORG,CHK)){nl(c);puts_(c,"Backup failed - skipped file write. RAM still set.",0xffe0);nl(c);return 1;}
	puts_(c,"Backup saved: \\\\crd0\\SYSRAM.BAK",0x07e0);nl(c);
	for(i=0;i<SZ;i++)BUF[i]=ORG[i];
	for(i=0;i<NLEN;i++)BUF[NOFF+i]=(unsigned char)name[i];
	n=wrfresh(SYS,BUF);
	if(rd(SYS,CHK)!=SZ||!same(BUF,CHK)){
		if(wrfresh(SYS,ORG)==SZ&&rd(SYS,CHK)==SZ&&same(ORG,CHK)){nl(c);puts_(c,"File write didn't stick; file restored. RAM still set.",0xffe0);nl(c);return 1;}
		return fail(c,"File write failed AND restore failed - run RSTNAME now.");
	}
	show(c,"sysram.dat now:",CHK,NOFF);
	nl(c);puts_(c,"Done. Power off/on to confirm it sticks.",0x07e0);nl(c);
	return 1;
}
int entry(u32 *a,u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a,u32 d){cur cc;(void)a;(void)d;fill(0,0,528,320,0);cc.x=cc.y=0;
	puts_(&cc,"NAMESET - set owner name (no keyboard)",0xffe0);nl(&cc);nl(&cc);
	run(&cc);nl(&cc);puts_(&cc,"Press YAKU/KETTEI to return (or 60 s)",0xffe0);wait_key(60);return -2;}
