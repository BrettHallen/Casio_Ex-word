/* SETNAME / RSTNAME (v2): owner name in \\drv0\sys_bak\sysram.dat (32-byte field, printable part 26, at offset 0x24).
 * v1 opened the existing file mode 2 and the write did not commit (file stayed 2048 B, name unchanged). In-place
 * overwrite is not supported here; a write only sticks on a freshly CREATED file (DRVTEST and the mappers all create).
 * So v2 reads the file, keeps the ORIGINAL in memory, backs it up to the card, then DELETEs sysram.dat and writes a
 * fresh copy. If anything fails it recreates the original from memory. There is a brief moment where the file does
 * not exist; the card also holds \\crd0\SYSRAM.BAK. */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
int sys_get_filesize(int);
#define SZ    2048
#define NOFF  0x24
#define NLEN  26
#define BUF   ((unsigned char *)0x74005000)   /* working copy to write */
#define ORG   ((unsigned char *)0x74005800)   /* untouched original, for recovery */
#define CHK   ((unsigned char *)0x74006000)   /* reread for verify */
static const char *SYS = "\\\\drv0\\sys_bak\\sysram.dat", *BAK = "\\\\crd0\\SYSRAM.BAK";
static int rd(const char *p, unsigned char *b){int fd=sys_open(p,1),n;if(fd<0)return fd;n=sys_read(fd,b,SZ);sys_close(fd);return n;}
/* create a fresh file and write SZ bytes (the only write that commits here) */
static int wrfresh(const char *p, const unsigned char *b){int fd,n;sys_delete(p);if(sys_create(p,1)<0)return -1;fd=sys_open(p,2);if(fd<0)return -2;n=sys_write(fd,b,SZ);sys_close(fd);return n;}
static int same(const unsigned char *a,const unsigned char *b){int i;for(i=0;i<SZ;i++)if(a[i]!=b[i])return 0;return 1;}
static int layout_ok(const unsigned char *b){const char *m="_FLASH_IS_ALIVE_";int i;for(i=0;m[i];i++)if(b[0x0a+i]!=(unsigned char)m[i])return 0;for(i=0;i<NLEN;i++)if(b[NOFF+i]<0x20||b[NOFF+i]>0x7e)return 0;return 1;}
static void show(cur *c,const char *t,const unsigned char *b){char s[NLEN+1];int i;for(i=0;i<NLEN;i++)s[i]=(char)b[NOFF+i];s[NLEN]=0;puts_(c,t,0xffff);puts_(c,"\"",0x07ff);puts_(c,s,0x07ff);puts_(c,"\"",0x07ff);nl(c);}
static int fail(cur *c,const char *m){nl(c);puts_(c,m,0xf800);nl(c);return 0;}

static int run(cur *c)
{
	int n,i;
#ifndef RESTORE
	char name[NLEN];
	const char *def="Clueless Engineer";
	n=rd(SYS,ORG);
	if(n!=SZ||!layout_ok(ORG))return fail(c,"Can't read sysram.dat as expected. Nothing changed.");
	show(c,"Current name: ",ORG);
	/* backup the untouched original to the card and read it back */
	if(wrfresh(BAK,ORG)!=SZ||rd(BAK,CHK)!=SZ||!same(ORG,CHK))return fail(c,"Backup to SYSRAM.BAK failed. Nothing changed.");
	puts_(c,"Backup saved: \\\\crd0\\SYSRAM.BAK",0x07e0);nl(c);
	for(i=0;i<SZ;i++)BUF[i]=ORG[i];
	for(i=0;i<NLEN;i++)name[i]=' ';
	{int fd=sys_open("\\\\crd0\\OWNER.TXT",1);if(fd>=0){char t[NLEN];int k=sys_read(fd,t,NLEN);sys_close(fd);for(i=0;i<k&&t[i]!='\r'&&t[i]!='\n';i++)name[i]=(t[i]>=0x20&&t[i]<=0x7e)?t[i]:' ';}
	 else for(i=0;def[i]&&i<NLEN;i++)name[i]=def[i];}
	for(i=0;i<NLEN;i++)BUF[NOFF+i]=(unsigned char)name[i];
#else
	n=rd(BAK,BUF);
	if(n!=SZ||!layout_ok(BUF))return fail(c,"No valid \\\\crd0\\SYSRAM.BAK. Nothing changed.");
	for(i=0;i<SZ;i++)ORG[i]=BUF[i];
	show(c,"Restoring name: ",BUF);
#endif
	n=wrfresh(SYS,BUF);
	if(n!=SZ){nl(c);puts_(c,"Write returned ",0xf800);hex(c,(u32)n);nl(c);}
	if(rd(SYS,CHK)!=SZ||!same(BUF,CHK)){
		/* put the original back from memory */
		if(wrfresh(SYS,ORG)==SZ&&rd(SYS,CHK)==SZ&&same(ORG,CHK))return fail(c,"Change didn't stick. Original restored, device unchanged.");
		return fail(c,"Change didn't stick AND restore failed! Run RSTNAME now.");
	}
	show(c,"New name:     ",CHK);
	{int fd=sys_open(SYS,1);int sz=fd>=0?sys_get_filesize(fd):-1;if(fd>=0)sys_close(fd);puts_(c,"file size now ",0xffff);hex(c,(u32)sz);nl(c);}
	nl(c);puts_(c,"Done, verified. Power off and on to check it sticks.",0x07e0);nl(c);
	return 1;
}
int entry(u32 *a,u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a,u32 d){cur cc;(void)a;(void)d;fill(0,0,528,320,0);cc.x=cc.y=0;
#ifndef RESTORE
	puts_(&cc,"SETNAME v2 - change the owner name",0xffe0);
#else
	puts_(&cc,"RSTNAME v2 - restore sysram.dat from SYSRAM.BAK",0xffe0);
#endif
	nl(&cc);nl(&cc);run(&cc);nl(&cc);puts_(&cc,"Press YAKU/KETTEI to return (or 60 s)",0xffe0);wait_key(60);return -2;}
