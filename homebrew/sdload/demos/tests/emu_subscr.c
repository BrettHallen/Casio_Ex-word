/* Runs SUBSCR.BIN in an SH-4 emulator together with the real OS code from a NOR dump, with a model of the small
 * panel's controller, its touch layer and the ADC. Usage: emu_subscr <NOR dump> <SUBSCR.BIN> <on|off|none> <outdir>
 * on / off = the panel at the start. "on" is played with the keys, "off" by touch only. none = the unit has no panel.
 * On a dump that isn't in the table below, SUBSCR has to leave everything alone, as it has to with "none".
 * Checks: every panel row stays inside 244 x 99, the OS's copy of the picture is untouched, the OS picture and the on/off and
 * touch state are back at the end. Writes the panel as PPM files. The CPU core is the one from ../../../exzim/tests/emu_z.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8; typedef int32_t s32;
static u8 *rom,*ram,win_[0x8000],il[0x1000],io[0x20000]; static u32 R[16],PR,PC,MACL,MACH,T,SR=0x40000000,Q,M,minsp=~0u; static unsigned long long icount;
static u8 rsec; static int fails; static const char *out;
#define RET 0xf0000300u
/* Where each OS keeps things, in RAM: its picture, panel state, touch flag, touch state. Then touch driver off / on, raw to pixel,
 * and two delays. The first two and the code came from the display service table (numbers 95 and 65), the rest from comparing the
 * dumps, so this doesn't lean on the search in subscr.h. */
static const struct { char id[5]; u32 fb, state, tflag, tstate, toff, ton, conv, d1, d2; } fws[] = {
 { "C468", 0x1ac96, 0x26950, 0x26d32, 0x2c67c, 0x80099bf0, 0x80099c70, 0x8009a876, 0x80039f7a, 0x80035e76 },
 { "C167", 0x18682, 0x2433c, 0x2990e, 0x2d2d0, 0x80080e08, 0x80080e88, 0x8008191c, 0x80039870, 0x8003562a },
 { "C197", 0x18682, 0x2433c, 0x2990e, 0x2d2d0, 0x80081028, 0x800810a8, 0x80081b3c, 0x80039950, 0x80035632 },
 { "C405", 0x1a7c2, 0x2647c, 0x2684e, 0x2ba0c, 0x800920d8, 0x80092158, 0x80092bf4, 0x800392ac, 0x8003539a },
 { "C410", 0x1a9c2, 0x2667c, 0x26a4e, 0x2bc0c, 0x80094f4c, 0x80094fcc, 0x80095a68, 0x8003932c, 0x8003540a },
 { "C413", 0x1a9c2, 0x2667c, 0x26a4e, 0x2bc0c, 0x80094f4c, 0x80094fcc, 0x80095a68, 0x8003932c, 0x8003540a },
 { "C436", 0x1a9c2, 0x2667c, 0x26a4e, 0x2bc0c, 0x80094f58, 0x80094fd8, 0x80095a74, 0x8003932c, 0x8003540a },
}, none, *fw = &none;
#define FB (fw->fb)
static int bytouch; static unsigned long long release_at, scan_start, scan_end; static long panelw;
/* small panel: index/data port at 0xB8000000, register select = bit 2 of port 0xA405013C */
static u16 reg[256],gram[99][256]; static int idx,gx,gy; static long rows,badpix;
static void panel(u16 v){panelw++;if(!(io[0x1013c]&4)){idx=v&0xff;if(idx==0x22){gy=reg[0x20];gx=reg[0x21];}return;}
 if(idx!=0x22){reg[idx]=v;return;}
 if(gx<6||gx>249||gy>98||!(reg[7]||1)){badpix++;return;} gram[gy][gx]=v;rows++;
 if(++gx>reg[0x53]){gx=reg[0x52];if(++gy>reg[0x51])gy=reg[0x50];}}
/* pen script: position in the visible area, or up */
static int px=-1,py; static int adcleft;
static int rawx(void){return 90+(px+3)*37/10;} static int rawy(void){return 120+(py+2)*8;}
static void lcdw(u16 v){(void)v;}
static u8*mem(u32 x,int w){u32 p=x&0x1fffffff;
 if(x>=0x74000000&&x<0x74008000)return win_+(x-0x74000000);
 if(x>=0xfd800000&&x<0xfd801000)return il+(x-0xfd800000);
 if(p<0x2000000&&x>=0x80000000){if(w){printf("ROM WRITE %08x pc %08x\n",x,PC);exit(2);}return rom+p;}
 if(p>=0x0c000000&&p<0x0c800000&&x>=0x80000000){if(w&&FB&&p-0x0c000000>=FB&&p-0x0c000000<FB+244*99*2){printf("OS PICTURE WRITTEN pc %08x\n",PC);exit(2);}return ram+(p-0x0c000000);}
 if(x>=0xa4040000&&x<0xa4060000)return io+(x-0xa4040000);
 printf("BAD ADDR %08x pc %08x pr %08x\n",x,PC,PR);exit(2);}
static u16 key(int w);
static u16 csr,csr2,adcch; static u32 miscw[8];
static int lastread;
static u32 rd(u32 x,int n){if(x==0x80020000)lastread=1;
 if((x>>16)==0xa413&&(x&0xffff)==0xfec2)return rsec; if((x>>16)==0xa44b)return key((x&15)/2);
 if(x==0xa4050134)return px>=0?0:2;               /* pen line, low = touching */
 if((x>>16)==0xa461){switch(x&0xff){case 0x8a:if(adcleft&&!--adcleft)csr&=~0x2000;return csr;case 0x88:return csr2;case 0x8c:return adcch;
  case 0x80:return px<0?0:rawy()<<6;case 0x82:return px<0?0x7fc0:(0x3ff-rawy()+3)<<6;case 0x84:return px<0?0:rawx()<<6;case 0x86:return px<0?0x7fc0:(0x3ff-rawx()+3)<<6;}}
 if((x>>16)==0xa408||(x>>16)==0xa414||(x>>16)==0xa415)return miscw[(x>>16)&7];
 if(x==0xb8000000)return 0;
 if(x&(n-1)){printf("UNALIGNED %08x\n",x);exit(2);}
 u8*p=mem(x,0);return n==1?p[0]:n==2?p[0]<<8|p[1]:(u32)p[0]<<24|p[1]<<16|p[2]<<8|p[3];}
static u16 mfb[320][528]; static int cmd,na,cx,cy; static u16 X[4],Y[4];
static void mainlcd(u16 v){if(!(io[0x1013c]&0x10)){cmd=v;na=0;if(v==0x2c){cx=X[0]<<8|X[1];cy=(Y[0]<<8|Y[1])-0x28;}return;}
 if(cmd==0x2a)X[na++&3]=v;else if(cmd==0x2b)Y[na++&3]=v;else if(cmd==0x2c&&cy<320&&cx<528){mfb[cy][cx]=v;if(++cx>(X[2]<<8|X[3])){cx=X[0]<<8|X[1];cy++;}}}
static void wr(u32 x,u32 v,int n){
 if(x==0xb4000000){mainlcd(v);return;} if(x==0xb8000000){panel(v);return;}
 if((x>>16)==0xa461){switch(x&0xff){case 0x8a:if(v&0x4000){printf("ADC interrupt enabled, pc %08x\n",PC);fails++;}if((v&0x2000)&&!(csr&0x2000)){if(adcch!=0x8000){printf("ADC not set to the panel\n");fails++;}adcleft=40;}csr=v;return;case 0x88:csr2=v;return;case 0x8c:adcch=v;return;case 0x8e:return;}}
 if((x>>16)==0xa408||(x>>16)==0xa414||(x>>16)==0xa415){miscw[(x>>16)&7]=v;return;}
 if(x&(n-1)){printf("UNALIGNED %08x\n",x);exit(2);}
 u8*p=mem(x,1);if(n==1)p[0]=v;else if(n==2){p[0]=v>>8;p[1]=v;}else{p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}}
/* only the things that need interrupts or other chips are stubbed: delays, the wake pair, and the whole OS touch driver on/off */
static int toff,ton,wakes;
static int hook(void){int k;
 if(fw==&none)return 0;if(PC==fw->d1||PC==fw->d2);else if(rom[0x1ff8d]=='4'&&rom[0x1ff8e]=='6'&&(PC==0x80040898||PC==0x8003fa80))wakes++;
 else if(PC==fw->toff){toff++;ram[fw->tflag]=0;}else if(PC==fw->ton){ton++;ram[fw->tflag]=1;}
 else return 0;
 for(k=1;k<8;k++)R[k]=0xdeadbee0+k;R[0]=0;PC=PR;return 1;}
static void step(int);
static void br(u32 t,int d){u32 pc=PC;if(d){PC=pc+2;step(1);}PC=t;}
static void step(int slot){u32 pc=PC;u16 o=rd(pc,2);int n=o>>8&15,m=o>>4&15,d=o&15;u32 t,v;s32 i8=(int8_t)o;
#define NX PC=pc+2
#define BAD {printf("OP %04x @%08x\n",o,pc);exit(2);}
 if((o&0xf0ff)==0x0002){R[n]=SR|T;PC=pc+2;return;} if((o&0xf0ff)==0x400e){SR=R[n]&~1u;T=R[n]&1;PC=pc+2;return;}
 if((o&0xf00f)==0x2007){Q=R[n]>>31;M=R[m]>>31;T=Q^M;PC=pc+2;return;} if(o==0x19){Q=M=T=0;PC=pc+2;return;}
 if((o&0xf00f)==0x3004){u32 q0=Q,r0;Q=R[n]>>31;R[n]=R[n]<<1|T;r0=R[n];if(q0==M){R[n]-=R[m];v=R[n]>r0;}else{R[n]+=R[m];v=R[n]<r0;}Q=Q^M^v;T=Q==M;PC=pc+2;return;}
 if((o&0xff00)==0xcc00||(o&0xff00)==0xcd00){printf("gbr op\n");exit(2);}
 switch(o>>12){
 case 0:switch(d){case 4:wr(R[n]+R[0],R[m],1);break;case 5:wr(R[n]+R[0],R[m],2);break;case 6:wr(R[n]+R[0],R[m],4);break;case 7:MACL=R[n]*R[m];break;
  case 0xc:R[n]=(int8_t)rd(R[m]+R[0],1);break;case 0xd:R[n]=(int16_t)rd(R[m]+R[0],2);break;case 0xe:R[n]=rd(R[m]+R[0],4);break;
  case 9:if(o==9)break;if(m==2){R[n]=T;break;}BAD case 8:T=o==0x18;break;case 0xb:if(o==0xb){t=PR;br(t,1);return;}if(o==0xab)break;BAD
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

static void shot(const char*n){char s[200];sprintf(s,"%s/%s.ppm",out,n);FILE*f=fopen(s,"wb");int x,y;fprintf(f,"P6 240 96 255\n");
 for(y=0;y<96;y++)for(x=0;x<240;x++){u16 c=gram[y+1][x+8];fputc((c>>11)*255/31,f);fputc((c>>5&63)*255/63,f);fputc((c&31)*255/31,f);}fclose(f);
 sprintf(s,"%s/%s_main.ppm",out,n);f=fopen(s,"wb");fprintf(f,"P6 528 320 255\n");for(y=0;y<320;y++)for(x=0;x<528;x++){u16 c=mfb[y][x];fputc((c>>11)*255/31,f);fputc((c>>5&63)*255/63,f);fputc((c&31)*255/31,f);}fclose(f);}
/* The script advances on key reads: the sketch loop reads the key once per turn */
static const short pen[][2]={{100,8},{-1,0},{30,40},{60,30},{90,60},{120,30},{150,60},{-1,0},{40,8},{-1,0},{20,80},{120,90},{235,80},{-1,0}};
#define PX(x,y) gram[(y)+1][(x)+8]
static int inked,nopanel;static int phase,pi,sub; static long kr; static int k_down;
static u16 key(int w){if(w!=3)return 0; kr++;
 if(fw==&none||nopanel){if(kr>300)k_down=1;if(kr>400)k_down=0;return k_down?1<<6:0;}
 if(phase==0&&kr>300){shot("1_testcard");kr=0;if(bytouch){px=120;py=50;release_at=icount+3000000;phase=2;}else{phase=1;k_down=1;}}
 else if(phase==1&&kr>50){k_down=0;phase=2;kr=0;}
 else if(phase==2&&kr>200000)rsec++;
 else if(phase==3){if(++sub>6){sub=0;if(pi==(int)(sizeof pen/sizeof pen[0])){shot("2_sketch");inked=PX(60,30)==0x1f&&PX(120,30)==0x1f&&PX(20,80)==0xf800&&PX(235,80)==0xf800&&PX(200,50)==0xffff;phase=4;kr=0;if(bytouch){px=215;py=8;}else k_down=1;}else{px=pen[pi][0];py=pen[pi][1];pi++;}}}
 else if(phase==4&&kr>50){k_down=0;px=-1;}
 if(phase==2&&io[0]==0&&PC>=0x74000800){/* waits for the second page to appear */ if(gram[1][8]==0&&gram[5][8]==0){phase=3;sub=0;}}
 return k_down?1<<6:0;}
int main(int c,char**v){int i,x,y,on;FILE*f;if(c<5)return 1;on=!strcmp(v[3],"on");nopanel=!strcmp(v[3],"none");bytouch=!on;out=v[4];
 rom=calloc(1,0x2000000);ram=calloc(1,0x800000);f=fopen(v[1],"rb");if(!f||fread(rom,1,0x2000000,f)<0x1000000){printf("dump?\n");return 1;}fclose(f);
 for(i=0;i<(int)(sizeof fws/sizeof fws[0]);i++)if(!memcmp(rom+0x1ff8c,fws[i].id,4))fw=&fws[i];
 f=fopen(v[2],"rb");memset(win_,0xa5,sizeof win_);i=fread(win_+0x800,1,0x7800,f);fclose(f);printf("%.4s%s, SUBSCR.BIN %d bytes, panel: %s\n",rom+0x1ff8c,fw==&none?" (not in the table)":"",i,v[3]);
 io[0x1013a]=nopanel?0:2;io[0x1013c]=0x14;ram[0x65]=3;                         /* model flag: has the panel; brightness 3 */
 /* the OS's picture = the Favourites screen from the XD-N4800 dump (16 colours, 4 bits a pixel), at 2,1 on white; stripes elsewhere */
 if(fw==&none||nopanel);else if(fw!=fws){for(y=0;y<99;y++)for(x=0;x<244;x++){u16 q=0x1234+x*0x841/8+y*77;ram[FB+(y*244+x)*2]=q>>8;ram[FB+(y*244+x)*2+1]=q;}}
 else{memset(ram+FB,0xff,244*99*2);const u8*g=rom+0x169a6cc,*pal=g+6,*d=pal+32;for(y=0;y<96;y++)for(x=0;x<240;x++){int q=d[y*120+x/2]>>(x&1?0:4)&15;memcpy(ram+FB+((y+1)*244+x+2)*2,pal+q*2,2);}}
 if(on&&fw!=&none){ram[fw->state+3]=3;for(y=0;y<99;y++)for(x=0;x<244;x++)gram[y][x+6]=ram[FB+(y*244+x)*2]<<8|ram[FB+(y*244+x)*2+1];ram[fw->tflag]=1;}
 {u32 cal[4]={90,120,947,2048};for(i=0;i<4;i++){ram[0x44+i*4]=cal[i]>>24;ram[0x45+i*4]=cal[i]>>16;ram[0x46+i*4]=cal[i]>>8;ram[0x47+i*4]=cal[i];}}

 /* the pen model against the OS's own raw-to-pixel code: it must give x + 3, y + 2 */
 if(fw!=&none&&!nopanel){int bad=0;ram[fw->tstate+3]=1;for(py=0;py<96;py+=5)for(px=0;px<240;px+=7){u32 a=0x8c700100;wr(a,rawx(),2);wr(a+2,rawy(),2);for(i=8;i<15;i++)R[i]=0;R[15]=0x8c700000;R[4]=a+16;R[5]=a;PR=RET;PC=fw->conv;while(PC!=RET)step(0);
  x=rd(a+16,4);y=rd(a+20,4);if(abs(x-px-3)>1||abs(y-py-2)>1)bad++;}
  px=-1;memset(ram+fw->tstate,0,4);printf("%-4s pen model agrees with the OS's own conversion\n",bad?"FAIL":"ok");fails+=bad!=0;}
 shot("0_before");
 R[15]=0x8c700000;PC=0x74000810;PR=RET;for(i=8;i<15;i++)R[i]=0x1000+i;
 while(PC!=RET){if(release_at&&icount>release_at){px=-1;release_at=0;}if(icount%4000000==0)rsec++;if(lastread&&!scan_start)scan_start=icount;if(panelw&&!scan_end)scan_end=icount;if(!hook())step(0);icount++;if(R[15]<minsp)minsp=R[15];if(icount>2000000000ull){printf("TIMEOUT phase %d pc %08x\n",phase,PC);return 1;}}
 shot("3_after");
#define CHK(t,e) do{int ok_=(e);printf("%-4s %s\n",ok_?"ok":"FAIL",t);fails+=!ok_;}while(0)
 if(fw==&none||nopanel){CHK("left the panel port and the touch layer alone",!panelw&&!toff&&!ton&&!csr);CHK("returned -2",(s32)R[0]==-2);return fails!=0;}
 for(y=0,i=0;y<99;y++)for(x=0;x<244;x++)i+=gram[y][x+6]!=(ram[FB+(y*244+x)*2]<<8|ram[FB+(y*244+x)*2+1]);
 CHK("OS picture back on the panel",i==0); CHK("no pixel outside the panel",badpix==0); CHK("returned -2",(s32)R[0]==-2);
 CHK("on/off state as before",(ram[fw->state+3]&2)==(on?2:0)); CHK("OS touch driver as before",ram[fw->tflag]==on&&toff==on&&ton==on);
 CHK("whole script played",phase==4); CHK("ink is where the pen was, blue stroke then red stroke",inked); CHK("interrupts not left masked",!(SR&0x10000000));
 for(i=8;i<15;i++)if(R[i]!=0x1000u+i){printf("FAIL r%d changed\n",i);fails++;}
 printf("the search took %.1f million instructions; ",(scan_end-scan_start)/1e6);printf("stack used %u bytes, %d wake calls, %llu instructions\n",0x8c700000-minsp,wakes,icount);return fails!=0;}
