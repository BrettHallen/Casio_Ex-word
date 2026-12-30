/* The DATAPLUS 4 ndump.d01 in an SH-3 emulator, against a real 16 MB NOR dump. Made from ../../ndump/tests/emu_ndump.c. It refuses SH-4A opcodes. It stops on any write to flash,
 * to RAM outside the stack, to an unexpected register, or to a file other than the dump. The clock chip runs on emulated time.
 * Usage: emu ndump.d01 NOR.BIN outdir. Environment: MODE (any of: card nocreate noopen full badsize nohdr exit norom zerorom noclock nokey held), CARD_W (KB/s) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8; typedef int32_t s32; typedef unsigned long long u64;
static u8 prog[0x8000]; static u8 *rom, *ram, win_[0x8000]; static u32 R[16], PR, PC, MACL, MACH, T, Q, M, SR = 0x40000000, minsp = 0xffffffff;
static u64 cyc; static u32 HZ, rammb = 16; static const char *mode = ""; static char *out;
static double card_w, card_r, seek_ms;
#define HAS(m) (strstr(mode, m) != 0)
static u32 num(const char *e, u32 d) { return getenv(e) ? (u32)strtoul(getenv(e), 0, 0) : d; }
static void die(const char *s, u32 x) { printf("STOP: %s %08x pc %08x\n", s, x, PC); exit(2); }
/* screen: two controllers, 240 pixels each, 1 bit per pixel; an address is only taken while port bit 1 is low */
static int frames, porthi = 1; static u32 adr[2]; static u8 fb[2][9601]; static u64 pixels;
static void picture(void)
{
	char s[300]; FILE *f; int x, y; sprintf(s, "%s/f%02d.pbm", out, frames++); f = fopen(s, "wb"); fprintf(f, "P4 480 320\n");
	for (y = 0; y < 320; y++) for (x = 0; x < 60; x++) fputc(fb[x / 30][y * 30 + x % 30], f);
	fclose(f);
}
static void panel(u32 x, u32 v, int n)
{
	int h = x >> 24 == 0xb5; u32 o = x & 0xffffff;
	if (o == 0 && n == 2) { if (porthi) die("address with the port bit high", v); adr[h] = (v & 0xff) << 8 | v >> 8; if (adr[h] >= 9600) die("panel address", adr[h]); return; }
	if (o == 0x8000 && n == 1) { if (!porthi) die("data with the port bit low", v); if (adr[h] > 9600) die("panel overrun", adr[h]); fb[h][adr[h]++] = v; pixels++; return; }
	die("panel access", x);
}
/* clock chip: 1/128 s counter, seconds, minutes. Starts at 59:50, so the tests run over the hour */
static u32 rtc(int r)
{
	u64 t = HAS("noclock") ? 0 : cyc * (HAS("fastclock") ? 256 : 128) / HZ; u32 s = (u32)(t / 128 / (HAS("fastclock") ? 2 : 1)) + 3590, v;
	if (r == 0xc0) return t & 127;
	v = r == 0xc2 ? s % 60 : r == 0xc4 ? s / 60 % 60 : 0xff;
	if (v == 0xff) die("clock register", r);
	return v / 10 << 4 | v % 10;
}
/* key rows: quiet at first, then a key goes down for a while and comes up. MODE=nokey: never. held: one is down at the start */
static int keydown, keyups; static u32 rows(void)
{
	static u32 n; n++;
	if (n == 1) picture();
	if (HAS("nokey")) return 0xff;
	if (HAS("held") && n < 5000) return 0xbf;
	if (n >= 200000 && n < 260000) { keydown = 1; return 0xbf; }
	if (keydown && n >= 260000) { keydown = 0; keyups++; }
	return 0xff;
}
static u32 ramofs(u32 p) { p -= 0x08000000; if (p >= rammb << 20) { if (HAS("norepeat")) return 0xffffffff; p &= (rammb << 20) - 1; } return p; }
/* On other hardware (MODE=other) a few reads of flash are fine: oswake.h compares some code words before it calls anything */
static u8 *mem(u32 x, int w)
{
	static u8 junk[4]; static int few; u32 p = x & 0x1fffffff, o;
	if (x >= 0x70000000 && x < 0x70008000) { if (w) die("PROGRAM WRITE", x); return prog + (x - 0x70000000); }
	if (x >= 0x74000000 && x < 0x74008000) return win_ + (x - 0x74000000);
	if (x < 0x80000000 || x >= 0xc0000000) die("bad address", x);
	if (p < 0x1000000) { if (w) die("FLASH WRITE", x); if (HAS("other") && p >= 0x20000 && ++few > 100) die("flash read on other hardware", x); return rom + p; }
	if (p >= 0x08000000 && p < 0x0c000000) {
		if (w && (x < 0x881f0000 || x >= 0x88200000)) die("RAM WRITE", x);
		if (!w && HAS("other") && (x < 0x881f0000 || x >= 0x88200000)) die("RAM read on other hardware", x);
		o = ramofs(p); return o == 0xffffffff ? junk : ram + o;
	}
	die("bad address", x); return 0;
}
#define FCSYS 0xf0000200u
#define RET   0xf0000300u
static u32 rd(u32 x, int n)
{
	u8 *p;
	if (x == 0xa4000124) return porthi ? 0xff : 0xfd;
	if (x == 0xa4000120) return rows();
	if (x == 0xfffffec2) return rtc(0xc2);
	if ((x >> 16 == 0xa415 || x >> 16 == 0xff00) && HAS("other")) die("CPU register on other hardware", x);
	if (x == 0xa4150000) return HAS("speedchange") && cyc > 5ull * HZ ? 0x8f001103 : 0x8f101103;
	if (x == 0xa4150024) return 0x5000;
	if (x == 0xa4150050) return 0x42ee;
	if (x == 0xff000030) return 0x10300b00;
	if (x == 0xff000044) return 0x2c00;
	if (x & (n - 1)) die("unaligned", x);
	p = mem(x, 0); return n == 1 ? p[0] : n == 2 ? p[0] << 8 | p[1] : (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}
static void wr(u32 x, u32 v, int n)
{
	u8 *p;
	if (x >> 24 == 0xb4 || x >> 24 == 0xb5) { panel(x, v, n); return; }
	if (x == 0xa4000124) { porthi = v >> 1 & 1; return; }
	if (x & (n - 1)) die("unaligned", x);
	p = mem(x, 1); if (n == 1) p[0] = v; else if (n == 2) { p[0] = v >> 8; p[1] = v; } else { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
}
/* card */
typedef struct { char n[64]; u8 d[0x1100000]; int sz, used; } file; static file fs[8]; static struct { file *f; int pos, mode, on; } fd[8];
static file *ff(const char *n, int mk)
{
	int i;
	for (i = 0; i < 8; i++) if (fs[i].used && !strcmp(fs[i].n, n)) return &fs[i];
	for (i = 0; mk && i < 8; i++) if (!fs[i].used) { fs[i].used = 1; fs[i].sz = 0; strcpy(fs[i].n, n); return &fs[i]; }
	return 0;
}
static int wakes;
static void spend(double sec) { cyc += (u64)(sec * HZ); }
static int hook(void)
{
	char s[128]; int k, i, n, h; s32 r = 0; file *f; u32 a;
	if (PC != FCSYS) return 0;
	k = (int)R[0]; h = (int)R[4];
	if (k == 0x6d) { wr(R[4], HAS("card") ? 1 : 0, 4); wr(R[5], 'N', 1); wr(R[5] + 1, 0, 1); R[0] = 0; PC = PR; return 1; }
	if (k == 0x34 || k == 0x35 || k == 0x37) {
		for (i = 0, a = R[4]; i < 127 && (s[i] = (char)rd(a++, 1)); i++) ;
		if (strncmp(s, HAS("card") ? "\\\\crd0\\L" : "\\\\drv0\\L", 8) || (strcmp(s + 11, "_NOR.BIN") && strcmp(s + 11, "_LOG.TXT"))) { printf("STOP: other file %s\n", s); exit(2); }
	} else if (h < 1 || h > 7 || !fd[h].on) die("bad file handle", R[4]);
	switch (k) {
	case 0x34: if (HAS("nocreate")) r = -1; else if (ff(s, 0)) die("create over a file", 0); else ff(s, 1); break;
	case 0x35: f = ff(s, 0); if (!f) r = -3; else { for (i = 1; i < 8; i++) if (fd[i].on && fd[i].f == f) die("delete of an open file", 0); f->used = 0; } break;
	case 0x37: f = ff(s, 0); r = -3; if (f && !HAS("noopen")) for (i = 1; i < 8; i++) if (!fd[i].on) { fd[i].on = 1; fd[i].f = f; fd[i].pos = 0; fd[i].mode = (int)R[5]; r = i; break; } break;
	case 0x38: fd[h].on = 0; break;
	case 0x3a: r = fd[h].f->sz - (HAS("badsize") ? 1 : 0); break;
	case 0x3b: if (HAS("noseek")) r = -1; else { fd[h].pos = (int)R[5]; r = (s32)R[5]; spend(seek_ms / 1000); } break;
	case 0x3c:
		if (fd[h].mode != 1) die("read, but opened to write", 0);
		for (i = 0, n = (int)R[6]; i < n && fd[h].pos < fd[h].f->sz; i++) wr(R[5] + i, fd[h].f->d[fd[h].pos++], 1);
		if (HAS("badcard") && strstr(fd[h].f->n, "TMP") && fd[h].pos > 100000) wr(R[5] + 40, 0x77, 1);
		r = i; spend(i / 1024.0 / card_r); break;
	case 0x3d:
		if (fd[h].mode != 3) die("write, but opened to read", 0);
		n = (int)R[6]; if (HAS("norom") && R[5] >> 28 == 8) n = 0; if (HAS("full") && fd[h].pos + n > 10000000) n = 0;
		if (HAS("cutbak") && strstr(fd[h].f->n, "BAK")) n = 10;
		for (i = 0; i < n; i++) fd[h].f->d[fd[h].pos++] = HAS("zerorom") && R[5] >> 28 == 8 ? 0 : rd(R[5] + i, 1);
		if (fd[h].pos > fd[h].f->sz) fd[h].f->sz = fd[h].pos;
		if (fd[h].pos % 0x800000 == 0x40000) picture(); r = n; spend(n / 1024.0 / card_w); break;
	default: die("system call", (u32)k);
	}
	for (i = 1; i < 8; i++) R[i] = 0xdeadbee0 + i;             /* a real call may change these */
	R[0] = (u32)r; PC = PR; return 1;
}
static void step(int);
static void br(u32 t,int d){u32 pc=PC;if(d){PC=pc+2;step(1);}PC=t;}
static void step(int slot){u32 pc=PC;u16 o=rd(pc,2);int n=o>>8&15,m=o>>4&15,d=o&15;u32 t,v;s32 i8=(int8_t)o;
#define NX PC=pc+2
#define BAD {printf("OP %04x @%08x\n",o,pc);exit(2);}
 if((o&0xf0ff)==0x0002){R[n]=SR|T;PC=pc+2;return;} if((o&0xf0ff)==0x400e){SR=R[n]&~1u;T=R[n]&1;PC=pc+2;return;}
 if((o&0xf00f)==0x2007){Q=R[n]>>31;M=R[m]>>31;T=Q^M;PC=pc+2;return;} if(o==0x19){Q=M=T=0;PC=pc+2;return;}
 if((o&0xf00f)==0x3004){u32 q0=Q,r0;Q=R[n]>>31;R[n]=R[n]<<1|T;r0=R[n];if(q0==M){R[n]-=R[m];v=R[n]>r0;}else{R[n]+=R[m];v=R[n]<r0;}Q=Q^M^v;T=Q==M;PC=pc+2;return;}
 switch(o>>12){
 case 0:switch(d){case 4:wr(R[n]+R[0],R[m],1);break;case 5:wr(R[n]+R[0],R[m],2);break;case 6:wr(R[n]+R[0],R[m],4);break;case 7:MACL=R[n]*R[m];break;
  case 0xc:R[n]=(int8_t)rd(R[m]+R[0],1);break;case 0xd:R[n]=(int16_t)rd(R[m]+R[0],2);break;case 0xe:R[n]=rd(R[m]+R[0],4);break;
  case 9:if(o==9)break;if(m==2){R[n]=T;break;}BAD case 8:T=o==0x18;break;case 0xb:if(o==0xb){t=PR;br(t,1);return;}BAD
  case 0xa:if(m==1)R[n]=MACL;else if(m==0)R[n]=MACH;else if(m==2)R[n]=PR;else BAD break;
  case 3:if(m==0){PR=pc+4;br(pc+4+R[n],1);return;}if(m==2){br(pc+4+R[n],1);return;}BAD default:BAD}break;
 case 1:wr(R[n]+d*4,R[m],4);break;
 case 2:switch(d){case 0:wr(R[n],R[m],1);break;case 1:wr(R[n],R[m],2);break;case 2:wr(R[n],R[m],4);break;case 4:v=R[m];wr(R[n]-1,v,1);R[n]-=1;break;case 5:v=R[m];wr(R[n]-2,v,2);R[n]-=2;break;case 6:v=R[m];wr(R[n]-4,v,4);R[n]-=4;break;
  case 7:T=(R[n]^R[m])>>31;break;case 8:T=!(R[n]&R[m]);break;case 9:R[n]&=R[m];break;case 0xa:R[n]^=R[m];break;case 0xb:R[n]|=R[m];break;case 0xc:v=R[n]^R[m];T=!(v&0xff)||!(v&0xff00)||!(v&0xff0000)||!(v>>24);break;case 0xd:R[n]=R[m]<<16|R[n]>>16;break;case 0xe:MACL=(u16)R[n]*(u16)R[m];break;case 0xf:MACL=(int16_t)R[n]*(int16_t)R[m];break;default:BAD}break;
 case 3:switch(d){case 0:T=R[n]==R[m];break;case 2:T=R[n]>=R[m];break;case 3:T=(s32)R[n]>=(s32)R[m];break;case 6:T=R[n]>R[m];break;case 7:T=(s32)R[n]>(s32)R[m];break;case 8:R[n]-=R[m];break;case 0xa:{uint64_t q=(uint64_t)R[n]-R[m]-T;R[n]=q;T=q>>32&1;}break;case 0xc:R[n]+=R[m];break;
  case 0xe:{uint64_t q=(uint64_t)R[n]+R[m]+T;R[n]=q;T=q>>32&1;}break;case 5:{uint64_t q=(uint64_t)R[n]*R[m];MACH=q>>32;MACL=q;}break;default:BAD}break;
 case 4:if(d==0xc||d==0xd){s32 s=R[m];if(s>=0)R[n]<<=s&31;else if(!(s&31))R[n]=d==0xc?(u32)((s32)R[n]>>31):0;else R[n]=d==0xc?(u32)((s32)R[n]>>(-s&31)):R[n]>>(-s&31);break;}
  switch(o&0xff){case 0x00:case 0x20:T=R[n]>>31;R[n]<<=1;break;case 0x01:T=R[n]&1;R[n]>>=1;break;case 0x21:T=R[n]&1;R[n]=(s32)R[n]>>1;break;case 0x08:R[n]<<=2;break;case 0x18:R[n]<<=8;break;case 0x28:R[n]<<=16;break;case 0x09:R[n]>>=2;break;case 0x19:R[n]>>=8;break;case 0x29:R[n]>>=16;break;
  case 0x10:T=--R[n]==0;break;case 0x11:T=(s32)R[n]>=0;break;case 0x15:T=(s32)R[n]>0;break;case 0x22:R[n]-=4;wr(R[n],PR,4);break;case 0x26:PR=rd(R[n],4);R[n]+=4;break;case 0x02:R[n]-=4;wr(R[n],MACH,4);break;case 0x06:MACH=rd(R[n],4);R[n]+=4;break;case 0x12:R[n]-=4;wr(R[n],MACL,4);break;case 0x16:MACL=rd(R[n],4);R[n]+=4;break;
  case 0x0b:t=R[n];PR=pc+4;br(t,1);return;case 0x2b:t=R[n];br(t,1);return;case 0x04:T=R[n]>>31;R[n]=R[n]<<1|T;break;case 0x05:T=R[n]&1;R[n]=R[n]>>1|T<<31;break;case 0x24:v=R[n]>>31;R[n]=R[n]<<1|T;T=v;break;case 0x25:v=R[n]&1;R[n]=R[n]>>1|T<<31;T=v;break;default:BAD}break;
 case 5:R[n]=rd(R[m]+d*4,4);break;
 case 6:switch(d){case 0:R[n]=(int8_t)rd(R[m],1);break;case 1:R[n]=(int16_t)rd(R[m],2);break;case 2:R[n]=rd(R[m],4);break;case 3:R[n]=R[m];break;case 4:v=(int8_t)rd(R[m],1);R[m]++;R[n]=v;break;case 5:v=(int16_t)rd(R[m],2);R[m]+=2;R[n]=v;break;case 6:v=rd(R[m],4);R[m]+=4;R[n]=v;break;case 7:R[n]=~R[m];break;case 8:v=R[m];R[n]=(v&0xffff0000)|(v&0xff)<<8|(v>>8&0xff);break;case 9:R[n]=R[m]<<16|R[m]>>16;break;case 0xa:{uint64_t q=0ull-R[m]-T;R[n]=q;T=q>>32&1;}break;case 0xb:R[n]=-R[m];break;case 0xc:R[n]=(u8)R[m];break;case 0xd:R[n]=(u16)R[m];break;case 0xe:R[n]=(int8_t)R[m];break;case 0xf:R[n]=(int16_t)R[m];break;}break;
 case 7:R[n]+=i8;break;
 case 8:switch(n){case 0:wr(R[m]+d,R[0],1);break;case 1:wr(R[m]+d*2,R[0],2);break;case 4:R[0]=(int8_t)rd(R[m]+d,1);break;case 5:R[0]=(int16_t)rd(R[m]+d*2,2);break;case 8:T=R[0]==(u32)i8;break;
  case 9:PC=T?pc+4+i8*2:pc+2;return;case 0xb:PC=!T?pc+4+i8*2:pc+2;return;case 0xd:case 0xf:{int tk=n==0xd?T:!T;if(tk){br(pc+4+i8*2,1);return;}}break;default:BAD}break;
 case 9:R[n]=(int16_t)rd(pc+4+(o&255)*2,2);break;
 case 0xa:case 0xb:{s32 q=(s32)((u32)o<<20)>>20;if(o>>12==0xb)PR=pc+4;br(pc+4+q*2,1);return;}
 case 0xc:switch(n){case 7:R[0]=((pc+4)&~3)+(o&255)*4;break;case 8:T=!(R[0]&(o&255));break;case 9:R[0]&=o&255;break;case 0xa:R[0]^=o&255;break;case 0xb:R[0]|=o&255;break;default:BAD}break;
 case 0xd:R[n]=rd(((pc+4)&~3)+(o&255)*4,4);break;
 case 0xe:R[n]=i8;break; default:BAD}
 (void)slot;NX;}

int main(int c, char **v)
{
	int i, sz; u32 same; FILE *f; u8 *was; file *q;
	if (c < 4) return 1;
	out = v[3]; HZ = 8000000; card_w = num("CARD_W", 300); if (getenv("MODE")) mode = getenv("MODE");
	rom = calloc(1, 0x1000000); ram = calloc(1, 0x4000000); was = calloc(1, 0x4000000);
	f = fopen(v[2], "rb"); if (!f || fread(rom, 1, 0x1000000, f) != 0x1000000) { printf("dump?\n"); return 1; } fclose(f);
	if (HAS("nohdr")) rom[0xff80] = 0;
	f = fopen(v[1], "rb"); memset(win_, 0xa5, sizeof win_); sz = (int)fread(prog, 1, sizeof prog, f); fclose(f);
	win_[0] = FCSYS >> 24; win_[1] = 0; win_[2] = 2; win_[3] = 0;
	R[15] = 0x881fff00; PC = 0x70000080; PR = RET; for (i = 8; i < 15; i++) R[i] = 0x1000 + (u32)i;
	if (HAS("exit")) { R[4] = 0x88001000; ram[0x1003] = was[0x1003] = 1; }
	while (PC != RET) { if (!hook()) step(0); cyc++; if (R[15] < minsp) minsp = R[15]; if (cyc > 900ull * HZ) die("never ends", 0); }
	for (i = 8; i < 15; i++) if (R[i] != 0x1000 + (u32)i) printf("STOP: r%d not preserved\n", i);
	for (i = 0; i < 8; i++) if (fd[i].on) printf("STOP: file left open\n");
	for (i = 0; i < 0x4000000; i++) if ((i < 0x1f0000 || i >= 0x200000) && ram[i] != was[i]) { printf("STOP: RAM changed\n"); break; }
	picture();
	for (i = 0, q = 0; i < 8; i++) if (fs[i].used && strstr(fs[i].n, "_NOR")) q = &fs[i];
	same = q && q->sz == 0x1000000 && !memcmp(q->d, rom, 0x1000000);
	printf("%-9s returned %d after %.0f s, %d bytes, stack %u, %d pictures, key %s, file: %s %s\n", mode[0] ? mode : "normal", (int)R[0],
	       (double)cyc / HZ, sz, 0x881fff00 - minsp, frames, keyups ? "pressed and released" : keydown ? "STILL DOWN" : "none", q ? q->n : "none", q ? (same ? "IDENTICAL to the flash" : "DIFFERENT") : "");
	for (i = 0; i < 8; i++) if (fs[i].used && strstr(fs[i].n, "_LOG")) { fs[i].d[fs[i].sz] = 0; printf("--- log\n%s---\n", fs[i].d); }
	return 0;
}
