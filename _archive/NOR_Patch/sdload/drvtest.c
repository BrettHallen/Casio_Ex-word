/* DRVTEST: SDBOOT program (XD-A4800). Checks the OS file API can write to the user area \\drv0.
 * Creates \\drv0\dtest.tmp, writes 64 bytes, reads them back, deletes it. No existing file is touched. */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int sys_open(const char *, int); int sys_close(int); int sys_read(int, void *, int);
int sys_create(const char *, int); int sys_delete(const char *); int sys_write(int, const void *, int);
static int slen(const char *s){int n=0;while(s[n])n++;return n;}
static void line(cur *c,int fd,const char *s,u32 v){char b[9];int i;for(i=0;i<8;i++)b[i]="0123456789ABCDEF"[(v>>(28-4*i))&15];b[8]=0;puts_(c,s,0xffff);puts_(c,b,0x07ff);nl(c);if(fd>=0){sys_write(fd,s,slen(s));sys_write(fd,b,8);sys_write(fd,"\r\n",2);}}
int entry(u32 *a, u32 d) __attribute__((section(".text.entry")));
int entry(u32 *a, u32 d){
	const char *tp="\\\\drv0\\dtest.tmp",*lp="\\\\crd0\\DRVTEST.TXT";
	unsigned char w[64],r[64];cur cc;int lf,fd,rc,i,ok=0;(void)a;(void)d;
	fill(0,0,528,320,0);cc.x=cc.y=0;
	puts_(&cc,"DRVTEST - can we write to \\\\drv0 ?",0xffe0);nl(&cc);nl(&cc);
	sys_delete(lp);sys_create(lp,1);lf=sys_open(lp,2);
	for(i=0;i<64;i++){w[i]=(unsigned char)(i*7+3);r[i]=0;}
	rc=sys_create(tp,1);              line(&cc,lf,"create   ",(u32)rc);
	fd=sys_open(tp,2);               line(&cc,lf,"open(w)  ",(u32)fd);
	if(fd>=0){rc=sys_write(fd,w,64);line(&cc,lf,"write    ",(u32)rc);rc=sys_close(fd);line(&cc,lf,"close    ",(u32)rc);}
	fd=sys_open(tp,1);               line(&cc,lf,"open(r)  ",(u32)fd);
	if(fd>=0){rc=sys_read(fd,r,64);line(&cc,lf,"read     ",(u32)rc);sys_close(fd);ok=rc==64;for(i=0;i<64;i++)if(r[i]!=w[i])ok=0;}
	rc=sys_delete(tp);               line(&cc,lf,"delete   ",(u32)rc);
	nl(&cc);puts_(&cc,ok?"RESULT: \\\\drv0 IS WRITABLE":"RESULT: no write to \\\\drv0",ok?0x07e0:0xf800);nl(&cc);
	if(lf>=0){const char *m=ok?"RESULT WRITABLE\r\n":"RESULT NOT WRITABLE\r\n";sys_write(lf,m,slen(m));sys_close(lf);}
	puts_(&cc,"Press YAKU/KETTEI to return (or 60 s)",0xffe0);wait_key(60);return -2;
}
