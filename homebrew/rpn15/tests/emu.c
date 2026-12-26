/* The SH-4 emulator of ../../big/tests by way of ../../gwbasic/tests, changed for RPN15. Usage: emu IMAGE.BIN [files for the card...] with
 * N4800=<C468_NOR.BIN>. SDBOOT.BIN goes to the card root, *.BIN, *.BIG and KEYMAP.DAT to \\HOMEBREW\\, the rest to \\RPN15\\, and those are written
 * to card/ at the end. It stops on writes to any other folder and to memory that is not ours, and on code the caches don't know about.
 * Input, on stdin: capital letters are the letter keys and digits the top row (Q = 1), . is B. Between { and }: ENTER DEL BACK UP DOWN LEFT RIGHT
 * PGUP PGDN AUDIO SHIFT are keys, S-x a key with SHIFT held, H-x a key held for half a second longer, P12 cell 12 of the touch pad,
 * M x,y the pen on the main screen at that pixel (m: half as long, L: until half a second later, D: until {U}), F a picture of both screens, T the text on the main screen (SHOWN and WAS: addresses of those variables), .n wait n/8 seconds,
 * # a comment. SPEED = instructions a second. KM = the key map for typing when the card has none. FULL=write or create: the card is full.
 * NOFOLDER=1: there is no \\RPN15\\. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <stdint.h>
typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8; typedef int32_t s32;
/* With N4800=<C468_NOR.BIN> in the environment the OS code for the small panel runs for real, against the models of the panel's
 * controller, touch layer and ADC from ../../sdload/demos/tests/emu_subscr.c. PANEL_ON=1: the panel is on when EXZIM starts. */
static u8 *rom,*ram,win_[0x8000]; static u8 font[96*12];
static unsigned long long icount;static u32 minsp=0xffffffff;static u32 R[16],PR,PC,MACL,MACH,T; static int N4;
#define NF 40
typedef struct{char n[128];u8 d[1000000];int sz,used;}file; static file fs[NF]; static struct{file*f;int pos,mode,on;}fd[16];
static int failsave=0,notready=0,sawjournal=0;
static file*ff(const char*n,int mk){for(int i=0;i<NF;i++)if(fs[i].used&&!strcasecmp(fs[i].n,n))return&fs[i];if(mk)for(int i=0;i<NF;i++)if(!fs[i].used){fs[i].used=1;fs[i].sz=0;strcpy(fs[i].n,n);return&fs[i];}return 0;}
static int done, idle; static u8 rsec; static u8 scr[1];
/* LCD: plain framebuffer */
static int rs=1,cmd; static u16 fb[320][528],X[4],Y[4]; static int na,px,py;
static void lcdw(u16 v){if(!rs){cmd=v;na=0;if(v==0x2c){px=X[0]<<8|X[1];py=(Y[0]<<8|Y[1])-0x28;}return;}
 if(cmd==0x2a){X[na++&3]=v;return;} if(cmd==0x2b){Y[na++&3]=v;return;}
 if(cmd==0x2c){int x2=X[2]<<8|X[3],y2=(Y[2]<<8|Y[3])-0x28;if(py>y2||py>319||px>527){printf("LCD OVERRUN\n");exit(2);}fb[py][px]=v;if(++px>x2){px=X[0]<<8|X[1];py++;}}}
/* small panel: index/data port at 0xB8000000, register select = bit 2 of port 0xA405013C */
#define FB 0x1ac96
static int pn; static u8 io[0x20000]; static u16 reg[256],gram[99][256]; static int idx,gx,gy,badpix,toff,ton; static int adcleft; static int penx,peny;
#define pnx penx
#define pny peny

static u32 SR=0x40000000,Q,M; static u16 csr,csr2,adcch; static u32 miscw[8];
static void panel(u16 v){if(!(io[0x1013c]&4)){idx=v&0xff;if(idx==0x22){gy=reg[0x20];gx=reg[0x21];}return;}
 if(idx!=0x22){reg[idx]=v;return;} if(gx<6||gx>249||gy>98){badpix++;return;} gram[gy][gx]=v; if(++gx>reg[0x53]){gx=reg[0x52];if(++gy>reg[0x51])gy=reg[0x50];}}
static int rawx(void){return 90+(pnx+3)*37/10;} static int rawy(void){return 120+(pny+2)*8;}
static u32 ramw(u32 a){return ram[a]<<8|ram[a+1];}
static u16 host_kbd_w(int w);
/* RAM model: 16 MB, or 8 MB seen twice; the OS's dirty cache lines; a stuck bit; an OS that keeps writing */
#define HI 0x00a00000u
static int mirror_,busy,stuck,flushed,isr; static u32 busyn; static struct{u32 a;u8 d[32];int on;}dl[64]; static u32 PCrom(void){return PC>=0x80000000&&PC<0x82000000;}
static u8 stale[2][0x1000000/32+1]; /* 0: RAM, 1: window */
static u8*line(u32 x){u32 p=x&0x1fffffff;if(x>=0x80000000&&p>=0x0c000000&&p<0x0d000000)return&stale[0][(p-0x0c000000)>>5];if(x>=0x74000000&&x<0x74008000)return&stale[1][(x-0x74000000)>>5];return 0;}
static void flush(u32 a){for(int i=0;i<64;i++)if(dl[i].on&&dl[i].a==(a&0x1fffffe0)-0x0c000000){memcpy(ram+dl[i].a,dl[i].d,32);dl[i].on=0;flushed++;}}
static void ramguard(u32 x,u32 p){if(isr||PCrom())return;if(x>=0x8ca00000&&x<0x8cc00000)return;if(x>=0x8c6f0000&&x<0x8c700000)return;if(x>=0x8c00a5bc&&x<0x8c00a5fc)return;/* the OS's timers, for sound */printf("WRITE OUTSIDE THE AREA %08x pc %08x\n",x,PC);exit(2);}
static u8*mem(u32 x,int w){u32 p=x&0x1fffffff;
 if(x>=0x80000000&&p>=0x0c000000&&p<0x0d000000){if(w)ramguard(x,p);p-=0x0c000000;return ram+(mirror_?p&0x7fffff:p);}
 if(x>=0x74000000&&x<0x74008000)return win_+(x-0x74000000);
 if(pn&&x>=0xa4040000&&x<0xa4060000)return io+(x-0xa4040000);
 if(w&&pn&&p>=0x0c000000+FB&&p<0x0c000000+FB+244*99*2){printf("OS PICTURE WRITTEN pc %08x\n",PC);exit(2);}
 if(p<0x2000000&&x>=0x80000000){if(w){printf("ROM WRITE %08x pc %08x\n",x,PC);exit(2);}return rom+p;}
 if(p>=0x0c000000&&p<0x0c800000&&x>=0x80000000)return ram+(p-0x0c000000);
 printf("BAD ADDR %08x pc %08x\n",x,PC);exit(2);}
#define FC334 0xf0000000u
#define FC344 0xf0000100u
#define FCSYS 0xf0000200u
#define RET   0xf0000300u
static unsigned long long speed=20000000,t0;
static u32 bcd(u32 v){return v/1000%10<<12|v/100%10<<8|v/10%10<<4|v%10;}
static u32 rtc(u32 a){unsigned long long t=(icount*128/speed)+t0;u32 s=t/128;switch(a){case 0xfec0:return t&127;case 0xfec2:return bcd(s%60);case 0xfec4:return bcd(s/60%60);case 0xfec6:return bcd(s/3600%24);case 0xfeca:return 0x23+s/86400;case 0xfecc:return 0x12;case 0xfece:return 0x2026;}printf("RTC %x\n",a);exit(2);}
/* Sound: I2C bus with the sound chip, the FSI port, the OS's four hardware timers and the clock registers. What reaches the
 * speaker goes to sound.raw (16 bits, big-endian, 16000 a second). MUTE=1: the chip does not answer. */
static u8 ostm[64],iic[0x20],chip[256]; static int ibyte,ifull,iack,ireg,iwrites,spk; static u32 fsi[256],cpg[64]; static u16 intc[128];
static int fifo[256],fn_,fr_,half_,fleft; static unsigned long long fat,dry,played,badsnd; static FILE*wav; static u32 evt;
static struct{u32 cor,cnt;u8 go,ctl;unsigned long long due;}tmu[8];
static int cpow(void){return (io[0x10124]&2)&&(io[0x10162]&1)&&!getenv("MUTE");}
static int soundon(void){return !(cpg[2]&0x100)&&!(cpg[15]&0x100)&&!(cpg[14]&0x200)&&(fsi[0x210/4]&1)&&!(io[0x10101]&0xff)&&!(io[0x1014e]&0x3f);}
static void fplay(void){unsigned long long per=speed/((cpg[2]&0xff)==0x57?16000:8042); if(!soundon()){fat=icount;return;}
 while(icount-fat>=per){fat+=per;int v=0;if(fr_){v=fifo[fn_];fn_=(fn_+1)&255;fr_--;}else dry++;
  if(cpow()&&chip[2]==0xb1&&chip[0]==0xd4&&!(chip[0xe]&0x20)){if(!wav)wav=fopen("sound.raw","wb");fputc(v>>16,wav);fputc(v>>8,wav);played++;}else if(v)badsnd++;}}
/* the main screen's touch chip, at 0x80 on the same bus. It pulls bit 2 of port 0xA40501FA low while the pen is down and it is watching,
 * but lets go when a position has been read, until the next one is ready some milliseconds later. The line can only be seen while its pin is set to input
 * (bits 10-11 of 0xA405011C = 2; 0 = interrupt), as every place in the OS that looks at it does first. (Taken from the ROM's code, not seen on a real unit yet.) The first
 * readings of a touch are off, later ones have some noise. x and y as pixels, with a calibration at 0x8C000054 like the one in the dump. */
static const u32 mcal[4]={0x9c,0x173,0x688,0xa83}; static int mx=-1,my,mdev,mrx,mrd,mreg,mwatch,mreads,mcmds; static u8 md[16],creg[32]; static unsigned long long mnext;
static void msample(void){int a=mcal[0]+(mx*2+1)*(int)mcal[2]/512,b=mcal[1]+(my*2+1)*(int)mcal[3]/512;if(mx<0)a=b=4095;else if(++mreads<2)a+=700,b-=300;else a+=mreads%3*9-9,b-=mreads%2*8-4;
 memset(md,0,16);md[0]=b>>4;md[1]=b<<4;md[2]=a>>4;md[3]=a<<4;mrd=0;}
static u32 iord(u32 x){
 if((x>>16)==0xa447){if(mrx&&(x&0xff)==0){if(mrd>13){printf("TOUCH CHIP READ TOO FAR\n");exit(2);}if(mrd==13)mnext=icount+speed/200;if(mreg<0x80&&mrd==0)return mreg==0x70?2:mreg==0x78?0x49:mreg==0x68?2|mwatch<<6:creg[mreg>>2];return md[mrd++];}if((x&0xff)==8){return iic[8];}return iic[x&0x1f];}
 if((x>>16)==0xfe3c){fplay();x&=0x3ff;if(x==8)return fr_<<8|(fr_?0:1);if(x==0x218)return 0;return fsi[x/4];}
 if((x>>16)==0xa415)return cpg[(x&0xff)/4]; if((x>>16)==0xa408)return intc[(x&0xff)/2];
 if(x==0xa44d00d8)return ~(u32)(icount*58/20); if(x==0xff000028)return evt;
 {int t=((x&0xff)-0x30)>>5,r=x&0x1f;r=(r-0x10)&0x1f;return r==0?tmu[t].go|(tmu[t].go&1)<<1:r==4?tmu[t].cor:r==8?tmu[t].cnt:tmu[t].ctl;}}
static void iowr(u32 x,u32 v,int n){if(n==1)v&=0xff;if(n==2)v&=0xffff;
 if((x>>16)==0xa447){x&=0x1f;if(x==4){if(v==0x94){iic[8]|=0x11;iic[8]&=~2;ibyte=ifull=spk=0;mrx=mdev=0;}else if(v==0x81){mrx=ifull&&iic[0]==0x81;if(!mrx){printf("I2C READ OF NOTHING\n");exit(2);}msample();}else if(v==0x90){spk=1;}iic[4]=v;return;}
  /* a byte goes out when WAIT is cleared, and WAIT comes back after its 8 bits; its answer can be seen one step later */
  if(x==8){iic[8]=(iic[8]&0xf1)|(iic[8]&v&0x0c)|(v&2?iic[8]&2:0);if(v&2)return;
   if(mrx&&!ifull){iic[8]|=3;if((iic[4]&0xff)==0xc0)iic[8]&=~0x10;return;}
   if(ifull){int a=cpow();ifull=0;if(ibyte==0&&(iic[0]&0xfe)==0x80)mdev=1;if(mdev){if(ibyte==1)mreg=iic[0];if(ibyte==2&&mreg<0x80)creg[mreg>>2]=iic[0];if(ibyte==1&&iic[0]>=0x80){mcmds++;if(iic[0]==0x80)mwatch=1;if(iic[0]==0x8d)mwatch=0;}iack=1;iic[8]&=~4;ibyte++;iic[8]|=2;return;}if(iack)iic[8]&=~4;else if(ibyte)iic[8]|=4;
    if(ibyte==0&&iic[0]!=0x24)a=0;if(ibyte==1)ireg=iic[0];if(ibyte==2&&a){chip[ireg]=iic[0];iwrites++;if(getenv("CHIP"))printf("chip %02X=%02X\n",ireg,iic[0]);}
    iack=a;ibyte++;iic[8]|=2;}
   else if(spk){spk=0;iic[8]&=~0x10;if(!iack)iic[8]|=4;}return;}
  if(x==0){if(!(iic[4]&0x80)||!(iic[8]&0x10)){printf("I2C BYTE WITH NO START\n");exit(2);}iic[0]=v;ifull=1;return;}
  iic[x]=v;return;}
 if((x>>16)==0xfe3c){fplay();x&=0x3ff;if(x==0x24){if(!half_){fleft=v;half_=1;}else{half_=0;if(fleft!=(int)v){printf("LEFT AND RIGHT DIFFER\n");exit(2);}if(fr_>=128){printf("PORT OVERFULL\n");exit(2);}fifo[(fn_+fr_)&255]=(int)(v<<8)>>8;fr_++;}return;}
  if(x==4&&(v&1)){fr_=0;fn_=0;half_=0;v&=~1;} fsi[x/4]=v;return;}
 if((x>>16)==0xa415){fplay();cpg[(x&0xff)/4]=v;fplay();return;} if((x>>16)==0xa408){intc[(x&0xff)/2]=v;return;}
 {int t=((x&0xff)-0x30)>>5,r=x&0x1f;r=(r-0x10)&0x1f;if(r==0){if((v&1)&&!(tmu[t].go&1))tmu[t].due=icount+(tmu[t].cnt+1)*speed/32768;tmu[t].go=v&1;}else if(r==4)tmu[t].cor=v;else if(r==8)tmu[t].cnt=v;else tmu[t].ctl=v;}}
#define IO(x) (pn&&(((x)>>16)==0xa447||((x)>>16)==0xfe3c||((x)>>16)==0xa415||((x)>>16)==0xa408||((x)>>8)==0xa44d00||(x)==0xff000028))
static u32 rd(u32 x,int n){
 if(pn&&x==0xa40501fa)return mwatch&&mx>=0&&icount>=mnext&&(io[0x1011c]>>2&3)==2?0:4;
 if(IO(x))return iord(x); if(x==0xa413fedc)return 0;
 if(pn){if(x==0xa4050134)return pnx>=0?0:2; if(x==0xb8000000)return 0;
  if((x>>16)==0xa461){switch(x&0xff){case 0x8a:if(adcleft&&!--adcleft)csr&=~0x2000;return csr;case 0x88:return csr2;case 0x8c:return adcch;
   case 0x80:return pnx<0?0:rawy()<<6;case 0x82:return pnx<0?0x7fc0:(0x3ff-rawy()+3)<<6;case 0x84:return pnx<0?0:rawx()<<6;case 0x86:return pnx<0?0x7fc0:(0x3ff-rawx()+3)<<6;}}
  if((x>>16)==0xa414)return miscw[(x>>16)&7];}
 else if(x==0xa405013c)return rs?0x10:0;
 if((x>>16)==0xa413)return rtc(x&0xffff); if((x>>16)==0xa44b)return host_kbd_w((x&15)/2);
 if(x==0xfd800334)return FC334; if(x==0xfd800344)return FC344; if(x==0xfd800f6c)return 0; if(x==0xfd800f60)return 1;
 if(x&(n-1)){printf("UNALIGNED %08x\n",x);exit(2);}
 u8*p=mem(x,0);return n==1?p[0]:n==2?p[0]<<8|p[1]:(u32)p[0]<<24|p[1]<<16|p[2]<<8|p[3];}
static void wr(u32 x,u32 v,int n){
 if(IO(x)){iowr(x,v,n);return;} if(x==0xa413fedc)return;
 if(x==0xb4000000){lcdw(v);return;} if(x==0xa405013c){rs=(v>>4)&1;if(!pn)return;}
 if(pn){if(x==0xb8000000){panel(v);return;}
  if((x>>16)==0xa461){switch(x&0xff){case 0x8a:if(v&0x4000){printf("ADC INTERRUPT ON pc %08x\n",PC);exit(2);}if((v&0x2000)&&!(csr&0x2000)){if(adcch!=0x8000){printf("ADC NOT ON THE PANEL\n");exit(2);}adcleft=40;}csr=v;return;case 0x88:csr2=v;return;case 0x8c:adcch=v;return;case 0x8e:return;}}
  if((x>>16)==0xa414){miscw[(x>>16)&7]=v;return;}}
 if(x&(n-1)){printf("UNALIGNED %08x\n",x);exit(2);}
 u8*p=mem(x,1),*l=line(x);if(l)*l=3;if(n==1)p[0]=v;else if(n==2){p[0]=v>>8;p[1]=v;}else{p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}}
static void str(u32 x,char*o){while((*o++=rd(x++,1)));}
static s32 f_open(u32 p,int m){char s[128];str(p,s);file*f=ff(s,0);if(!f)return -3;if(m&4)sawjournal++;for(int i=1;i<16;i++)if(!fd[i].on){fd[i].on=1;fd[i].f=f;fd[i].pos=0;fd[i].mode=m;return i;}return -9;}
static s32 f_write(int h,u32 b,int n){if(failsave&&strstr(fd[h].f->n,"drv0"))return -5;for(int i=0;i<n;i++)fd[h].f->d[fd[h].pos++]=rd(b+i,1);if(fd[h].pos>fd[h].f->sz)fd[h].f->sz=fd[h].pos;return n;}
/* the XD-N4800 OS functions that sdload/oswake.h calls: first code words, planted in the empty ROM and caught when called */
static const u32 osf[5]={0x80040898,0x8003fa80,0x8009abc0,0x8009ac2c,0x8009abf6}; static int wakes,pens,pendet; static int pen(void);
static const u16 osw[5][4]={{0x4f22,0xb921,9,0x2008},{0x4f22,0xd69a,0x6060,0xc801},{0x4f22,0xd280,0x420b,0xe400},{0x2fe6,0x4f22,0xbf6d,0xee01},{0x4f22,0xd272,0x420b,0xe400}};
static void plant(void){for(int i=0;i<5;i++)for(int k=0;k<4;k++){u8*p=rom+(osf[i]&0x1fffffff)+k*2;p[0]=osw[i][k]>>8;p[1]=osw[i][k];}}
static int calls,shortat=-1;static long readn;
static int hook(void){s32 r;if(PC==FCSYS){calls++;if(R[0]==0x34||R[0]==0x35){char q[128];str(R[4],q);if(strncasecmp(q,"\\\\crd0\\RPN15\\",13)){printf("WRITE TO %s\n",q);exit(2);}if(R[0]==0x34&&(getenv("NOFOLDER")||getenv("FULL")&&strstr(getenv("FULL"),"create"))){R[0]=-3;PC=PR;return 1;}}if(R[0]==0x3d&&getenv("FULL")){R[0]=-5;PC=PR;return 1;}}char s[128];int k;
 if(pn){r=0;k=1;if(PC==0x80035e76||PC==0x80039f7a);else if(PC==0x80099bf0){toff++;ram[0x26d32]=0;}else if(PC==0x80099c70){ton++;ram[0x26d32]=1;}else k=0;
  if(k){for(k=1;k<8;k++)R[k]=0xdeadbee0+k;R[0]=0;PC=PR;return 1;}}
 if(pn&&PC==0x8009ac2c)pens++,host_kbd_w(0);          /* a pad read moves the script on, then the OS code runs */
 for(k=0;k<(pn?2:5);k++)if(PC==osf[k]){r=0;if(k==0)wakes++;if(k==2)pendet=1;if(k==4)pendet=0;if(k==3){pens++;if(!pendet){printf("PEN READ WITHOUT DETECT\n");exit(2);}r=pen();}
  for(k=1;k<8;k++)R[k]=0xdeadbee0+k;R[0]=r;PC=PR;return 1;}
 static const u32 os[2][4]={{0x802b316e,0x802b30dc,0x802b3544,0x802b328c},{0x802dcaaa,0x802dca1e,0x802dce9e,0x802dcb3a}};
 static const u32 lo[2][3]={{0x80040490,0x800406c4,0x80040934},{0x800414d2,0x800417a8,0x80041b22}};
 static const u32 inner[2]={0x8003d1a4,0x8003db78},rdy[2]={0x80083434,0x8009e140};
 if(PC==FC334){if(R[0]!=0x13){printf("bad svc\n");exit(2);}PC=inner[N4];return 1;}
 if(PC==FC344){if(R[0]!=0x0d)exit(2);if(notready){R[0]=0;PC=PR;return 1;}PC=rdy[N4];return 1;}
 if(PC==os[N4][0]||PC==lo[N4][0])r=f_open(R[4],R[5]);
 else if(PC==os[N4][1])goto del; else if(PC==os[N4][2]||PC==lo[N4][1])r=f_write(R[4],R[5],R[6]);
 else if(PC==os[N4][3]||PC==lo[N4][2]){fd[R[4]].on=0;r=0;}
 else if(PC==FCSYS){k=R[0];switch(k){
  case 0x34:str(R[4],s);r=ff(s,1)?0:-1;break; case 0x35:del:{str(R[4],s);file*f=ff(s,0);r=-3;if(f){f->used=0;r=0;}}break;
  case 0x37:r=f_open(R[4],R[5]);break; case 0x38:fd[R[4]].on=0;r=0;break; case 0x3a:r=fd[R[4]].f->sz;break;
  case 0x3b:fd[R[4]].pos=R[5];r=R[5];break;
  case 0x3f:case 0x40:{static int it;static char dirp[128];if(k==0x3f){str(R[4],dirp);*strrchr(dirp,'*')=0;*strrchr(dirp,'*')=0;it=0;wr(R[5],1,4);}else;u32 nm=k==0x3f?R[6]:R[5],at=k==0x3f?R[7]:R[6];r=-1;for(;it<NF;it++)if(fs[it].used&&!strncasecmp(fs[it].n,dirp,strlen(dirp))){const char*q=fs[it].n+strlen(dirp);do wr(nm++,*q,1);while(*q++);wr(at,0x20,4);it++;r=0;break;}}break;
  case 0x41:r=0;break;
  case 0x3c:{int h=R[4],n=R[6],i;if(shortat>=0&&readn+n>shortat){r=-5;break;}readn+=n;for(i=0;i<n&&fd[h].pos<fd[h].f->sz;i++)wr(R[5]+i,fd[h].f->d[fd[h].pos++],1);r=i;}break;
  case 0x3d:if(strstr(fd[R[4]].f->n,"drv0")){printf("DIRECT drv0 WRITE\n");exit(2);}r=f_write(R[4],R[5],R[6]);break; default:printf("sys %x\n",k);exit(2);}}
 else return 0;
 /* clobber caller-saved like a real call */ for(k=1;k<8;k++)R[k]=0xdeadbee0+k; R[0]=r;PC=PR;return 1;}
static void step(int);
static void br(u32 t,int d){u32 pc=PC;if(d){PC=pc+2;step(1);}PC=t;}
static void step(int slot){u32 pc=PC;{u8*l=line(pc);if(l&&*l){printf("STALE CODE %08x (%s)\n",pc,*l&1?"not written back":"no icbi");exit(2);}}u16 o=rd(pc,2);int n=o>>8&15,m=o>>4&15,d=o&15;u32 t,v;s32 i8=(int8_t)o;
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
  case 3:if(m==10||m==11){u8*l=line(R[n]);if(l)*l&=2;break;}if(m==14){u8*l=line(R[n]);if(l&&!(*l&1))*l=0;break;}if(m==0){PR=pc+4;br(pc+4+R[n],1);return;}if(m==2){br(pc+4+R[n],1);return;}BAD default:BAD}break;
 case 1:wr(R[n]+d*4,R[m],4);break;
 case 2:switch(d){case 0:wr(R[n],R[m],1);break;case 1:wr(R[n],R[m],2);break;case 2:wr(R[n],R[m],4);break;case 4:v=R[m];wr(R[n]-1,v,1);R[n]-=1;break;case 5:v=R[m];wr(R[n]-2,v,2);R[n]-=2;break;case 6:v=R[m];wr(R[n]-4,v,4);R[n]-=4;break;
  case 7:T=(R[n]^R[m])>>31;break;case 8:T=!(R[n]&R[m]);break;case 9:R[n]&=R[m];break;case 0xa:R[n]^=R[m];break;case 0xb:R[n]|=R[m];break;case 0xc:v=R[n]^R[m];T=!(v&0xff)||!(v&0xff00)||!(v&0xff0000)||!(v>>24);break;case 0xd:R[n]=R[m]<<16|R[n]>>16;break;case 0xe:MACL=(u16)R[n]*(u16)R[m];break;case 0xf:MACL=(int16_t)R[n]*(int16_t)R[m];break;default:BAD}break;
 case 3:switch(d){case 0:T=R[n]==R[m];break;case 2:T=R[n]>=R[m];break;case 3:T=(s32)R[n]>=(s32)R[m];break;case 6:T=R[n]>R[m];break;case 7:T=(s32)R[n]>(s32)R[m];break;case 8:R[n]-=R[m];break;case 0xa:{uint64_t q=(uint64_t)R[n]-R[m]-T;R[n]=q;T=q>>32&1;}break;case 0xc:R[n]+=R[m];break;
  case 0xe:{uint64_t q=(uint64_t)R[n]+R[m]+T;R[n]=q;T=q>>32&1;}break;case 5:{uint64_t q=(uint64_t)R[n]*R[m];MACH=q>>32;MACL=q;}break;case 0xd:{int64_t q=(int64_t)(s32)R[n]*(s32)R[m];MACH=(uint64_t)q>>32;MACL=q;}break;default:BAD}break;
 case 4:if(d==0xc||d==0xd){s32 s=R[m];if(s>=0)R[n]<<=s&31;else if(!(s&31))R[n]=d==0xc?(u32)((s32)R[n]>>31):0;else R[n]=d==0xc?(u32)((s32)R[n]>>(-s&31)):R[n]>>(-s&31);break;}
  switch(o&0xff){case 0xa9:case 0xe9:v=R[n];R[0]=rd(v,1)<<24|rd(v+1,1)<<16|rd(v+2,1)<<8|rd(v+3,1);if(m==14)R[n]=v+4;break;case 0x00:case 0x20:T=R[n]>>31;R[n]<<=1;break;case 0x01:T=R[n]&1;R[n]>>=1;break;case 0x21:T=R[n]&1;R[n]=(s32)R[n]>>1;break;case 0x08:R[n]<<=2;break;case 0x18:R[n]<<=8;break;case 0x28:R[n]<<=16;break;case 0x09:R[n]>>=2;break;case 0x19:R[n]>>=8;break;case 0x29:R[n]>>=16;break;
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
static int frame_no,touch;static void dump(int);
static void dump(int n)
{
	char s[64]; FILE *f; int x, y; sprintf(s, "eframes/f%03d.ppm", n); f = fopen(s, "wb"); fprintf(f, "P6 528 320 255\n");
	for (y = 0; y < 320; y++) for (x = 0; x < 528; x++) { u16 c = fb[y][x]; fputc((c >> 11) << 3, f); fputc(((c >> 5) & 63) << 2, f); fputc((c & 31) << 3, f); }
	fclose(f);
	if (!pn) return;
	sprintf(s, "eframes/p%03d.ppm", n); f = fopen(s, "wb"); fprintf(f, "P6 240 96 255\n");
	for (y = 0; y < 96; y++) for (x = 0; x < 240; x++) { u16 c = gram[y + 1][x + 8]; fputc((c >> 11) << 3, f); fputc(((c >> 5) & 63) << 2, f); fputc((c & 31) << 3, f); }
	fclose(f);
}
static int pen(void){return 0;}
static u8 km[64];
static u16 down[8]; static unsigned long long kt; static int kstate; static u16 want[8];
static void setkey(int k,u16*d){int c=km[k];if(c<0x60)d[c>>4]|=1<<(c&15);else{printf("KEY %d NOT MAPPED\n",k);exit(2);}}
static const char SH[]="1234567890.",ST[]="QWERTYUIOPB";
static const char *const KN[]={"SPACE","DEL","ENTER","SHIFT","UP","DOWN","","LEFT","RIGHT","PGUP","PGDN","BACK","AUDIO","LUP","LDOWN","LLEFT","LRIGHT"};
static int keyname(const char*s){for(int i=0;i<17;i++)if(!strcmp(s,KN[i]))return 26+i;if(s[0]>='A'&&s[0]<='Z'&&!s[1])return s[0]-'A';printf("KEY NAME %s\n",s);exit(2);}
/* called whenever the program looks at the keyboard: press, 1/16 s, let go, 1/16 s, next */
static void script(void){int c,n;char w[40];unsigned long long q=speed/16;
 if(icount<kt)return;
 if(kstate){memset(down,0,sizeof down);penx=-1;mx=-1;mreads=0;kstate=0;kt=icount+q;return;}
 memset(want,0,sizeof want);c=getchar();if(c==EOF){printf("script ended early\n");dump(frame_no++);exit(3);}
 if(c=='\n'){return;}
 if(c=='{'){for(n=0;(c=getchar())!='}'&&n<39;)w[n++]=c;w[n]=0;
  if(!strcmp(w,"F")){dump(frame_no++);return;}
  if(w[0]=='#')return;
  if(!strcmp(w,"T")){u32 a=strtoul(getenv("SHOWN"),0,16),b=strtoul(getenv("WAS"),0,16);int c;printf("[");for(;(c=rd(a,1));a++)putchar(c);printf("]");
   for(int y=0;y<9;y++){printf(" |");for(int x=0;(c=rd(b+y*90+x,1));x++)putchar(c<8?'~':c);}printf(" | card calls %d\n",calls);return;} if(w[0]=='.'){kt=icount+atoi(w+1)*speed/8;return;}
  if(!strcmp(w,"U")){mx=-1;kt=icount+q;return;}
  if(strchr("MmLD",w[0])&&w[1]==' '){if(!mwatch){printf("NOBODY WATCHES THE MAIN SCREEN\n");exit(2);}sscanf(w+2,"%d,%d",&mx,&my);mreads=0;kstate=w[0]!='D';kt=icount+(w[0]=='m'?q:w[0]=='M'?q*2:q*8);return;}
  if(w[0]=='P'&&w[1]<='9'){n=atoi(w+1);penx=n%10*24+12;peny=n/10*24+12;kstate=1;kt=icount+q*2;return;}
  if(!strncmp(w,"S-",2)){setkey(29,want);setkey(keyname(w+2),want);}else if(!strncmp(w,"H-",2)){setkey(keyname(w+2),want);q+=speed;}else setkey(keyname(w),want);
 }else if(c==' ')setkey(26,want);else if(c>='A'&&c<='Z')setkey(c-'A',want);
 else{const char*p=c?strchr(SH,c):0;if(!p){printf("CAN'T TYPE %c\n",c);exit(2);}setkey(ST[p-SH]-'A',want);}
 memcpy(down,want,sizeof down);kstate=1;kt=icount+q;}
/* a scan starts at word 0; the launcher never reads that word */
static u16 host_kbd_w(int w){static unsigned long long at0;if(!w){script();at0=icount;}else if(icount-at0>speed)script();return down[w&7];}
static unsigned long long maxi;static int onbig;static void tick(void){static int n;rsec++;(void)n;if(SR>>4&15)return;if(R[15]&3){printf("BAD STACK POINTER\n");exit(2);}isr=1;for(int i=1;i<=16;i++)wr(R[15]-i*4,0xbadbad00+i,4);isr=0;if(R[15]>=0x8ca00000)onbig++;}
/* one of the OS's timers is due: run the ROM's interrupt function, and through it the program's */
static void timers(void){static const u32 ev[5]={0,0xc20,0xc40,0x900,0xd00};if(!pn||SR&0x100000f0)return;
 for(int t=1;t<=4;t++)if((tmu[t].go&1)&&(tmu[t].ctl&1||1)&&icount>=tmu[t].due){tmu[t].due+=(tmu[t].cor+1)*(unsigned long long)speed/32768;if(tmu[t].due<icount)tmu[t].due=icount;
  u32 r[16],pc=PC,pr=PR,h=MACH,l=MACL,sr=SR,q=Q,m=M,tt=T;memcpy(r,R,sizeof r);if(R[15]&3){printf("BAD STACK POINTER\n");exit(2);}
  R[15]-=48;SR|=0xd0;evt=ev[t];tmu[t].ctl|=2;PC=0x8005e48c;PR=RET;while(PC!=RET){if(!hook())step(0);icount++;}
  if(MACH!=h||MACL!=l){printf("INTERRUPT CHANGES MACH/MACL\n");exit(2);}for(int i=8;i<15;i++)if(R[i]!=r[i]){printf("INTERRUPT CHANGES r%d\n",i);exit(2);}
  memcpy(R,r,sizeof r);PC=pc;PR=pr;SR=sr;Q=q;M=m;T=tt;return;}}
int main(int c,char**v){int i;penx=-1;if(getenv("KM")){FILE*k=fopen(getenv("KM"),"rb");fread(km,1,64,k);fclose(k);}if(getenv("SPEED"))speed=atoll(getenv("SPEED"));t0=(23ull*3600+14*60+5)*128;rom=calloc(1,0x2000000);ram=calloc(1,0x1000000);
 if(getenv("N4800")){FILE*f=fopen(getenv("N4800"),"rb");if(!f||fread(rom,1,0x2000000,f)!=0x2000000){printf("dump?\n");return 1;}fclose(f);pn=1;
  cpg[2]=0x157;cpg[14]=0x200;cpg[15]=0x100;fsi[0x210/4]=1;fsi[0x214/4]=0x111;fsi[0]=fsi[3]=0x20;iic[8]=0;io[0x10100]=0x01;io[0x1014e]=0x80;io[0x10142]=1;
  {static const u32 tb[16]={0,0x80099000,800,800,0,0x8009ccbe,192,192,0,0x80044524,2400,2400,1,0x8009d988,8000,8000};u32 k=getenv("TIMERS")?strtoul(getenv("TIMERS"),0,16):0x0001;
   for(i=0;i<64;i++){u32 w=i/4%4?tb[i/4]:(k>>(12-i/16*4)&15)==15?~0u:k>>(12-i/16*4)&15;ram[0xa5bc+i]=w>>(24-i%4*8);}for(i=0;i<20;i++)ram[0xa67c+i]=0xa55a5aa5u>>(24-i%4*8);memcpy(ostm,ram+0xa5bc,64);}
  io[0x1013a]=2;io[0x1013c]=0x14;ram[0x65]=3;for(i=0;i<244*99*2;i++)ram[FB+i]=i*7+(i>>8);
  for(i=0;i<16;i++)ram[0x54+i]=mcal[i/4]>>(24-i%4*8);if(!getenv("NOMAIN"))io[0x1013a]=2;else io[0x1013a]=0;
  if(getenv("PANEL_ON")){ram[0x26953]=3;ram[0x26d32]=1;}
  {static const u32 cal[4]={90,120,947,2048};for(i=0;i<16;i++)ram[0x44+i]=cal[i/4]>>(24-i%4*8);}
 }else plant();
 for(i=2;i<c;i++){FILE*f=fopen(v[i],"rb");char n[64];const char*b=strrchr(v[i],'/');sprintf(n,strstr(b,"SDBOOT")?"\\\\crd0\\%s":(strstr(b,".BIN")||strstr(b,".BIG")||strstr(b,"KEYMAP"))?"\\\\crd0\\HOMEBREW\\%s":"\\\\crd0\\RPN15\\%s",b+1);if(strstr(b,"KEYMAP")){FILE*k=fopen(v[i],"rb");fread(km,1,64,k);fclose(k);}file*q=ff(n,1);q->sz=fread(q->d,1,sizeof q->d,f);fclose(f);}
 {u32 x=1;for(i=0;i<0x1000000;i++)if(i>=0x200000){x=x*1103515245+12345;ram[i]=x>>16;}}
 if(getenv("OTHER"))rom[0x1ff8f]='0'; if(getenv("SHORT"))shortat=atoi(getenv("SHORT"));
 if(getenv("MAX"))maxi=atoll(getenv("MAX"))*speed;
 u8*was=malloc(0x1000000);memcpy(was,ram,0x1000000);for(i=0;i<8;i++)if(dl[i].on)memcpy(was+dl[i].a,dl[i].d,32);
 FILE*f=fopen(v[1],"rb");memset(win_,0xa5,sizeof win_);int sz=fread(win_+0x800,1,0x7800,f);printf("image %d bytes\n",sz);
 win_[0]=FCSYS>>24;win_[1]=FCSYS>>16;win_[2]=FCSYS>>8;win_[3]=0;R[15]=0x8c700000;memset(stale,0,sizeof stale);PC=0x74000810;PR=RET;for(i=8;i<15;i++)R[i]=0x1000+i;
 while(PC!=RET){if(!hook())step(0);icount++;timers();if(icount%(speed/8)==0)tick();if(maxi&&icount>maxi){printf("TOO LONG\n");dump(frame_no++);exit(3);}if(R[15]<minsp)minsp=R[15];}
 for(i=8;i<15;i++)if(R[i]!=0x1000u+i)printf("r%d NOT PRESERVED\n",i);
 for(i=0;i<16;i++)if(fd[i].on)printf("LEAKED FD\n");
 if(pn){int bad=cpow()||(cpg[2]!=0x157)||cpg[14]!=0x200||cpg[15]!=0x100||io[0x10100]!=1||io[0x10101]||io[0x1014e]!=0x80||memcmp(ram+0xa5bc,ostm,64)||(tmu[1].go|tmu[2].go|tmu[3].go)&1;
  printf("sound: %llu samples heard, port ran dry %llu times, %llu lost, %d chip writes, OS state %s\n",played,dry,badsnd,iwrites,bad?"NOT BACK":"back");}
 for(i=0;i<64;i++)if(dl[i].on)flush(dl[i].a+0x0c000000);
 {int lo=0;for(i=0x200000;i<0x1000000;i++)if((i<0x6f0000||i>=0x700000)&&(i<HI||i>=0xc00000))lo+=ram[i]!=was[i];
  printf("rest of RAM changed: %d, clock ticks on the big stack: %d, card calls: %d, interrupts %s\n",lo,onbig,calls,SR&0xf0?"STILL OFF":"on");}
 if(getenv("RAMOUT")){FILE*g=fopen(getenv("RAMOUT"),"wb");fwrite(ram+HI,1,0x200000,g);fclose(g);}
 if(0){int x,y,on=getenv("PANEL_ON")!=0;for(i=y=0;y<99;y++)for(x=0;x<244;x++)i+=gram[y][x+6]!=ramw(FB+(y*244+x)*2);
  printf("panel: %s\n",i?"OS PICTURE NOT BACK":badpix?"PIXELS OUTSIDE":((ram[0x26953]&2)!=0)!=on||ram[0x26d32]!=on||toff!=on||ton!=on?"STATE NOT BACK":SR&0x10000000?"INTERRUPTS MASKED":"OS picture and state back");}
 if(getenv("LAST"))dump(999);
 if(pn)printf("main screen: %d commands, chip %s, port %04x\n",mcmds,mwatch?"on":"off",io[0x1011c]<<8|io[0x1011d]);
 printf("returned %d, stack used %u bytes, %d wake calls, %d pad reads\n",(int)R[0],0x8c700000-minsp,wakes,pens);
 mkdir("card",0777);for(i=0;i<NF;i++)if(fs[i].used&&strstr(fs[i].n,"\\RPN15\\")){char o[160];sprintf(o,"card/%s",strrchr(fs[i].n,'\\')+1);f=fopen(o,"wb");fwrite(fs[i].d,1,fs[i].sz,f);fclose(f);printf("card: %s %d\n",strrchr(fs[i].n,'\\')+1,fs[i].sz);}
 return 0;}