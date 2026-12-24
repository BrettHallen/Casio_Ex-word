/* BENCH.BIN in an SH-4 emulator with a clock of known speed, so that the numbers it shows can be checked.
 * The instruction part is the one from ../../exzim/tests/emu_z.c. Model: one instruction = one cycle, HZ cycles a second; the clock
 * chip runs on that time; the card has fixed speeds. It stops on any write to flash, to RAM outside the program's window and the
 * stack, to an unexpected register, or to a file other than the three BENCH files.
 * Usage: emu BENCH.BIN outdir. Settings from the environment:
 *   HZ, CARD_W, CARD_R (KB/s), SEEK_MS, RAM_MB, ID (firmware code), DUMP (a NOR dump instead of an empty ROM),
 *   MODE (any of: noclock fastclock nocard full badcard noseek speedchange other norepeat cutbak), CSV (file to put on the card as BENCH.CSV) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8; typedef int32_t s32; typedef unsigned long long u64;
static u8 *rom, *ram, win_[0x8000]; static u32 R[16], PR, PC, MACL, MACH, T, Q, M, SR = 0x40000000, minsp = 0xffffffff;
static u64 cyc; static u32 HZ, rammb = 16; static const char *mode = ""; static char *out;
static double card_w, card_r, seek_ms;
#define HAS(m) (strstr(mode, m) != 0)
static u32 num(const char *e, u32 d) { return getenv(e) ? (u32)strtoul(getenv(e), 0, 0) : d; }
static void die(const char *s, u32 x) { printf("STOP: %s %08x pc %08x\n", s, x, PC); exit(2); }
/* screen */
static int rs = 1, cmd, na, px, py, frames; static u16 fb[320][528], X[4], Y[4]; static u64 pixels;
static void lcdw(u16 v)
{
	if (!rs) { cmd = v; na = 0; if (v == 0x2c) { px = X[0] << 8 | X[1]; py = (Y[0] << 8 | Y[1]) - 0x28; } return; }
	if (cmd == 0x2a) { X[na++ & 3] = v; return; }
	if (cmd == 0x2b) { Y[na++ & 3] = v; return; }
	if (cmd == 0x2c) {
		int x2 = X[2] << 8 | X[3], y2 = (Y[2] << 8 | Y[3]) - 0x28;
		if (py > y2 || py > 319 || px > 527 || px < 0 || py < 0) die("pixel outside", (u32)(py << 16 | px));
		fb[py][px] = v; pixels++; if (++px > x2) { px = X[0] << 8 | X[1]; py++; }
	}
}
static void picture(void)
{
	char s[300]; FILE *f; int x, y; sprintf(s, "%s/f%02d.ppm", out, frames++); f = fopen(s, "wb"); fprintf(f, "P6 528 320 255\n");
	for (y = 0; y < 320; y++) for (x = 0; x < 528; x++) { u16 c = fb[y][x]; fputc((c >> 11) << 3, f); fputc(((c >> 5) & 63) << 2, f); fputc((c & 31) << 3, f); }
	fclose(f);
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
static int keyread; static u64 lastkey;
static u32 keysc(int r)                /* a long wait for a key = take a picture and press one */
{
	static int down;
	if (cyc - lastkey > HZ / 20) keyread = 0;
	lastkey = cyc;
	if (++keyread == 600) { picture(); down = 1; }
	return down && r == 4 ? 0x100 : 0;
}
static u32 ramofs(u32 p) { p -= 0x0c000000; if (p >= rammb << 20) { if (HAS("norepeat")) return 0xffffffff; p &= (rammb << 20) - 1; } return p; }
/* On other hardware (MODE=other) a few reads of flash are fine: oswake.h compares some code words before it calls anything */
static u8 *mem(u32 x, int w)
{
	static u8 junk[4]; static int few; u32 p = x & 0x1fffffff, o;
	if (x >= 0x74000000 && x < 0x74008000) return win_ + (x - 0x74000000);
	if (x < 0x80000000 || x >= 0xc0000000) die("bad address", x);
	if (p < 0x2000000) { if (w) die("FLASH WRITE", x); if (HAS("other") && p >= 0x20000 && ++few > 100) die("flash read on other hardware", x); return rom + p; }
	if (p >= 0x0c000000 && p < 0x10000000) {
		if (w && (x < 0x8c1f0000 || x >= 0x8c200000)) die("RAM WRITE", x);
		if (!w && HAS("other") && (x < 0x8c1f0000 || x >= 0x8c200000)) die("RAM read on other hardware", x);
		o = ramofs(p); return o == 0xffffffff ? junk : ram + o;
	}
	die("bad address", x); return 0;
}
#define FCSYS 0xf0000200u
#define RET   0xf0000300u
static u32 rd(u32 x, int n)
{
	u8 *p;
	if (x == 0xa405013c) return rs ? 0x10 : 0;
	if (x >> 8 == 0xa413fe) return rtc(x & 255);
	if (x >> 16 == 0xa44b) return keysc(x & 15);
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
	if (x == 0xb4000000) { lcdw(v); return; }
	if (x == 0xa405013c) { rs = (v >> 4) & 1; return; }
	if (x & (n - 1)) die("unaligned", x);
	p = mem(x, 1); if (n == 1) p[0] = v; else if (n == 2) { p[0] = v >> 8; p[1] = v; } else { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
}
/* card */
typedef struct { char n[64]; u8 d[600000]; int sz, used; } file; static file fs[8]; static struct { file *f; int pos, mode, on; } fd[8];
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
	/* with a dump: the OS's "a key was pressed" routines that oswake.h calls would change OS memory and the screen */
	if (PC == 0x8003fb6c || PC == 0x8003ee4e || PC == 0x80040898 || PC == 0x8003fa80) { wakes++; PC = PR; return 1; }
	if (PC != FCSYS) return 0;
	k = (int)R[0]; h = (int)R[4];
	if (k == 0x34 || k == 0x35 || k == 0x37) {
		for (i = 0, a = R[4]; i < 127 && (s[i] = (char)rd(a++, 1)); i++) ;
		if (strncmp(s, "\\\\crd0\\BENCH.", 13)) { printf("STOP: other file %s\n", s); exit(2); }
	} else if (h < 1 || h > 7 || !fd[h].on) die("bad file handle", R[4]);
	switch (k) {
	case 0x34: if (HAS("nocard")) r = -1; else if (ff(s, 0)) die("create over a file", 0); else ff(s, 1); break;
	case 0x35: f = ff(s, 0); if (!f) r = -3; else { for (i = 1; i < 8; i++) if (fd[i].on && fd[i].f == f) die("delete of an open file", 0); f->used = 0; } break;
	case 0x37: f = ff(s, 0); r = -3; if (f) for (i = 1; i < 8; i++) if (!fd[i].on) { fd[i].on = 1; fd[i].f = f; fd[i].pos = 0; fd[i].mode = (int)R[5]; r = i; break; } break;
	case 0x38: fd[h].on = 0; break;
	case 0x3a: r = fd[h].f->sz; break;
	case 0x3b: if (HAS("noseek")) r = -1; else { fd[h].pos = (int)R[5]; r = (s32)R[5]; spend(seek_ms / 1000); } break;
	case 0x3c:
		if (fd[h].mode != 1) die("read, but opened to write", 0);
		for (i = 0, n = (int)R[6]; i < n && fd[h].pos < fd[h].f->sz; i++) wr(R[5] + i, fd[h].f->d[fd[h].pos++], 1);
		if (HAS("badcard") && strstr(fd[h].f->n, "TMP") && fd[h].pos > 100000) wr(R[5] + 40, 0x77, 1);
		r = i; spend(i / 1024.0 / card_r); break;
	case 0x3d:
		if (fd[h].mode != 2) die("write, but opened to read", 0);
		n = (int)R[6]; if (HAS("full") && fd[h].pos + n > 50000) n = 0;
		if (HAS("cutbak") && strstr(fd[h].f->n, "BAK")) n = 10;
		for (i = 0; i < n; i++) fd[h].f->d[fd[h].pos++] = rd(R[5] + i, 1);
		if (fd[h].pos > fd[h].f->sz) fd[h].f->sz = fd[h].pos;
		r = n; spend(n / 1024.0 / card_w); break;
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
  case 9:if(o==9)break;if(m==2){R[n]=T;break;}BAD case 8:T=o==0x18;break;case 0xb:if(o==0xb){t=PR;br(t,1);return;}if(o==0xab)break;BAD
  case 0xa:if(m==1)R[n]=MACL;else if(m==0)R[n]=MACH;else if(m==2)R[n]=PR;else BAD break;
  case 3:if(m==10||m==11)break;if(m==12){wr(R[n],R[0],4);break;}if(m==0){PR=pc+4;br(pc+4+R[n],1);return;}if(m==2){br(pc+4+R[n],1);return;}BAD default:BAD}break;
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
	int i, sz, left = 0; u32 x = 1; char s[300]; FILE *f; u8 *was; const char *id = getenv("ID") ? getenv("ID") : "C104";
	if (c < 3) return 1;
	out = v[2]; HZ = num("HZ", 8000000); card_w = num("CARD_W", 300); card_r = num("CARD_R", 1000); seek_ms = num("SEEK_MS", 4);
	rammb = num("RAM_MB", 16); if (getenv("MODE")) mode = getenv("MODE");
	rom = calloc(1, 0x2000000); ram = malloc(0x4000000);
	if (getenv("DUMP")) { f = fopen(getenv("DUMP"), "rb"); if (!f || fread(rom, 1, 0x2000000, f) != 0x2000000) { printf("dump?\n"); return 1; } fclose(f); }
	else { memcpy(rom + 0x1ff80, "CASIODICS04R", 12); memcpy(rom + 0x1ff8c, id, 4); }
	if (HAS("other")) memcpy(rom + 0x1ff80, "CASIODICS03 ", 12);
	for (i = 0; i < 0x4000000; i++) { x = x * 1103515245 + 12345; ram[i] = x >> 28 ? x >> 16 : 0; }
	was = malloc(0x4000000); memcpy(was, ram, 0x4000000);
	if (getenv("CSV")) { file *q = ff("\\\\crd0\\BENCH.CSV", 1); f = fopen(getenv("CSV"), "rb"); q->sz = (int)fread(q->d, 1, sizeof q->d, f); fclose(f); }
	f = fopen(v[1], "rb"); memset(win_, 0xa5, sizeof win_); sz = (int)fread(win_ + 0x800, 1, 0x7800, f); fclose(f);
	win_[0] = FCSYS >> 24; win_[1] = 0; win_[2] = 2; win_[3] = 0;
	R[15] = 0x8c1fff00; PC = 0x74000810; PR = RET; for (i = 8; i < 15; i++) R[i] = 0x1000 + (u32)i;
	while (PC != RET) { if (!hook()) step(0); cyc++; if (R[15] < minsp) minsp = R[15]; if (cyc > 900ull * HZ) die("never ends", 0); }
	for (i = 8; i < 15; i++) if (R[i] != 0x1000 + (u32)i) printf("STOP: r%d not preserved\n", i);
	for (i = 0; i < 8; i++) if (fd[i].on) printf("STOP: file left open\n");
	for (i = 0; i < 0x4000000; i++) if ((i < 0x1f0000 || i >= 0x200000) && ram[i] != was[i]) printf("STOP: RAM changed\n"), i = 0x4000000;
	for (i = 0; i < 8; i++) if (fs[i].used) { left++; sprintf(s, "%s/%s", out, fs[i].n + 7); f = fopen(s, "wb"); fwrite(fs[i].d, 1, fs[i].sz, f); fclose(f); printf("file %s\n", fs[i].n + 7); }
	printf("returned %d after %.1f s, image %d bytes, stack %u bytes, %d files, %d wake calls\n", (int)R[0], (double)cyc / HZ, sz, 0x8c1fff00 - minsp, left, wakes);
	return 0;
}
