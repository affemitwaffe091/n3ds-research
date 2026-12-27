#include "../include/3ds.h"
#include "../include/3ds/services/mvd.h"
#include <3ds/services/l2b.h>
#include <3ds/services/y2r2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define ROOT "sdmc:/3ds/mvd-remote-lab/"
#define MAGIC 0x3144564d
#define W 64
#define H 64
#define Y (W*H)
#define NV (Y*3/2)
#define WORK (16*1024*1024)
#define CAP (128*1024)
#define OK MVD_STATUS_OK
#define PIC MVD_STATUS_PICTURE_READY
typedef struct {u32 magic,id,mode,count;} Job;
static u8 *work,*stream,*out;
static u32 last,step,frames;
static u64 ticks;
static FILE *logf;
static char output_path[128],trace_path[128];
static bool done(Result r,u32 s){last=(u32)r;step=s;if(logf){fprintf(logf,"%lu %08lx\n",(unsigned long)s,(unsigned long)last);fflush(logf);}return r==0||r==OK;}
static void status(Job j,const char *state){
 char path[128];snprintf(path,sizeof path,ROOT "%s-%lu.json",state,(unsigned long)j.id);
 FILE *f=fopen(path,"w");if(!f)return;
 fprintf(f,"{\"id\":%lu,\"mode\":%lu,\"state\":\"%s\",\"step\":%lu,\"result\":\"%08lx\",\"frames\":%lu,\"ms\":%.4f}\n",(unsigned long)j.id,(unsigned long)j.mode,state,(unsigned long)step,(unsigned long)last,(unsigned long)frames,1000.0*ticks/SYSCLOCK_ARM11);
 fflush(f);fclose(f);
}
static unsigned morton(unsigned x,unsigned y){unsigned m=0;for(int i=0;i<3;i++)m|=((x>>i)&1)<<(2*i)|((y>>i)&1)<<(2*i+1);return m;}
static unsigned tile(unsigned x,unsigned y){return (y/4)*W*4+(x/8)*32+(y%4)*8+x%8;}
static bool writeout(const u8 *p,u32 n){
 FILE *f=fopen(output_path,"ab");if(!f)return false;bool ok=fwrite(p,1,n,f)==n;return fclose(f)==0&&ok;
}
static bool guards(const u8 *p,u32 n){for(u32 i=0;i<64;i++)if(p[n+i]!=0xa5)return false;return true;}
static bool pp(u32 mode) {
 bool opened=false,initialized=false,ready=false,pass=false;
 u32 n=mode==2?32*32*2:mode==5?Y*4:Y*2;
 u8 *src=work,*dst=work+0x10000;
 memset(src,0,NV+64);memset(dst,0xa5,n+64);
 for(u32 y=0;y<H;y++)for(u32 x=0;x<W;x++)src[mode==1?tile(x,y):y*W+x]=16+((x*3+y*5)%220);
 for(u32 y=0;y<H/2;y++)for(u32 x=0;x<W;x++)src[Y+(mode==1?tile(x,y):y*W+x)]=(x&1)?(64+(y*3)%128):(64+((x/2)*3)%128);
 GSPGPU_FlushDataCache(src,NV+64);GSPGPU_FlushDataCache(dst,n+64);
 if(!done(mvdstdOpen(),1))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),2))goto end;initialized=true;
 if(!done(MVDSTD_PpInitialize(),3))goto end;ready=true;
 MVDSTD_Config c={0};
 c.input_type=(MVDSTD_InputFormat)(mode==1?0x020002:0x020001);
 c.inwidth=W;c.inheight=H;c.physaddr_colorconv_indata=osConvertVirtToPhys(src);
 c.input_cb_bus_address=osConvertVirtToPhys(src+Y);
 c.output_type=mode==5?MVD_OUTPUT_BGR32:MVD_OUTPUT_BGR565;
 if(mode==6)c.output_type=MVD_OUTPUT_YUYV422;
 c.outwidth=mode==2?32:W;c.outheight=mode==2?32:H;
 c.physaddr_outdata0=osConvertVirtToPhys(dst);
 c.rgb_transform=1;c.alpha=255;
 if(mode==3)c.rotation=5;
 if(mode==4)c.brightness=16;
 if(!done(MVDSTD_SetConfig(&c),4))goto end;
 {u64 t=svcGetSystemTick();Result r=MVDSTD_PpGetResult();ticks=svcGetSystemTick()-t;if(!done(r,5))goto end;}
 GSPGPU_InvalidateDataCache(dst,n+64);
 if(!guards(dst,n)){step=6;goto end;}
 for(u32 i=0;i<n;i++)if(dst[i]!=0xa5){frames=1;break;}
 pass=frames&&writeout(dst,n);
end:
 if(ready)MVDSTD_PpRelease();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static u8 *plane(u32 bus,u32 va,u32 n){
 u32 base=osConvertVirtToPhys(work),vbase=(u32)osConvertOldLINEARMemToNew(work);
 if(bus<base||n>WORK||bus-base>WORK-n||va!=vbase+(bus-base))return NULL;
 return work+(bus-base);
}
static bool vp8pop(bool flush){
 for(unsigned k=0;k<12;k++){
  MVDSTD_Vp8Picture p={0};
  Result r=MVDSTD_Vp8NextPicture(flush,&p);done(r,14);
  if(r==OK)return true;
  if(r!=PIC||frames>=16||p.frame_width!=W||p.frame_height!=H||p.coded_width!=W||p.coded_height!=H||p.luma_stride!=W||p.chroma_stride!=W||p.concealed_macroblocks||p.output_layout>1)return false;
  u8 *l=plane(p.luma_bus_address,p.luma_vaddr,Y),*c=plane(p.chroma_bus_address,p.chroma_vaddr,Y/2);
  if(!l||!c){step=15;return false;}
  GSPGPU_InvalidateDataCache(l,Y);GSPGPU_InvalidateDataCache(c,Y/2);
  for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++)out[y*W+x]=l[p.output_layout?tile(x,y):y*W+x];
  for(unsigned y=0;y<H/2;y++)for(unsigned x=0;x<W/2;x++){
   unsigned off=p.output_layout?tile(2*x,y):y*W+2*x;
   out[Y+y*W/2+x]=c[off];out[Y+Y/4+y*W/2+x]=c[off+1];
  }
  if(!writeout(out,NV))return false;
  frames++;
 }
 return false;
}
static bool codec(Job j,FILE *f){
 bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);GSPGPU_FlushDataCache(work,WORK);
 if(!done(mvdstdOpen(),10))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),11))goto end;initialized=true;
 if(!done(MVDSTD_Vp8Initialize(j.mode==8?MVD_WEBP:MVD_VP8,0,j.mode==8?1:6,0),12))goto end;ready=true;
 for(u32 i=0;i<j.count;i++){
  u32 n;if(fread(&n,4,1,f)!=1||n<10||n>CAP||fread(stream,1,n,f)!=n)goto end;
  if(i==0 && ((stream[0]&1)||stream[3]!=0x9d||stream[4]!=1||stream[5]!=0x2a||(stream[6]|((stream[7]&0x3f)<<8))!=W||(stream[8]|((stream[9]&0x3f)<<8))!=H)){step=16;goto end;}
  memset(stream+n,0,64);GSPGPU_FlushDataCache(stream,n+64);
  MVDSTD_Vp8Input in={.stream_vaddr=(u32)osConvertOldLINEARMemToNew(stream),.stream_bus_address=osConvertVirtToPhys(stream),.size=n};
  for(unsigned attempt=0;attempt<2;attempt++){
   u64 t=svcGetSystemTick();Result r=MVDSTD_Vp8Decode(&in);ticks+=svcGetSystemTick()-t;done(r,13);
   if(r==MVD_STATUS_HEADERS_READY){
    MVDSTD_Vp8Info inf={0};if(attempt||!done(MVDSTD_Vp8GetInfo(&inf),17)||inf.coded_width!=W||inf.coded_height!=H)goto end;
    continue;
   }
   if(r!=MVD_STATUS_PICTURE_DECODED&&r!=MVD_STATUS_STREAM_PROCESSED&&r!=OK)goto end;
   if(!vp8pop(false))goto end;
   break;
  }
 }
 if(!vp8pop(true))goto end;
 pass=frames==j.count&&fgetc(f)==EOF;
end:
 if(ready)MVDSTD_Vp8Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool aux(u32 mode){
 bool pass=false,busy=true,recv=false;
 u32 n=Y*4;memset(out,0xa5,n+64);GSPGPU_FlushDataCache(out,n+64);
 if(mode==9||mode==10){
  L2B_Engine e=mode==9?L2B_ENGINE_0:L2B_ENGINE_1;
  u16 *s=(u16*)stream;for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++)s[y*W+x]=((x&31)<<11)|((y&63)<<5)|((x+y)&31);
  GSPGPU_FlushDataCache(stream,Y*2);
  if(!done(l2bInit(e),20))return false;
  if(!done(L2BU_SetInputFormat(e,L2B_RGB565),21)||!done(L2BU_SetOutputFormat(e,L2B_RGBA8888),22)||!done(L2BU_SetInputLineWidth(e,W),23)||!done(L2BU_SetInputLines(e,H),24)||!done(L2BU_SetAlpha(e,255),25))goto l2end;
  if(!done(L2BU_SetSending(e,stream,Y*2,W*2,0),26)||!done(L2BU_SetReceiving(e,out,n,W*8*4,0),27))goto l2end;
  {u64 t=svcGetSystemTick();if(!done(L2BU_StartConversion(e),28))goto l2end;
   while(svcGetSystemTick()-t<SYSCLOCK_ARM11){if(!done(L2BU_IsBusyConversion(e,&busy),29)||!done(L2BU_IsDoneReceiving(e,&recv),30))goto l2end;if(!busy&&recv)break;svcSleepThread(10000);}
   ticks=svcGetSystemTick()-t;}
  if(!busy&&recv){GSPGPU_InvalidateDataCache(out,n+64);pass=guards(out,n)&&writeout(out,n);frames=pass;}
 l2end:
  L2BU_StopConversion(e);l2bExit(e);return pass;
 }
 if(mode==11){
  for(unsigned i=0;i<Y;i++)stream[i]=i%4;memset(stream+Y,128,Y/2);
  GSPGPU_FlushDataCache(stream,NV);
  if(!done(y2r2Init(),40))return false;
  Y2R2U_ConversionParams p={.input_format=Y2R2_INPUT_YUV420_INDIV_8,.output_format=Y2R2_OUTPUT_RGB_32,.rotation=Y2R2_ROTATION_NONE,.block_alignment=Y2R2_BLOCK_LINE,.input_line_width=W,.input_lines=H,.standard_coefficient=0,.alpha=255};
  Y2R2U_ColorCoefficients c={.rgb_Y=64};
  if(!done(Y2R2U_SetConversionParams(&p),41)||!done(Y2R2U_SetCoefficients(&c),42)||!done(Y2R2U_SetSpacialDithering(false),43)||!done(Y2R2U_SetTemporalDithering(false),44))goto yend;
  if(!done(Y2R2U_SetSendingY(stream,Y,W,0),45)||!done(Y2R2U_SetSendingU(stream+Y,Y/4,W/2,0),46)||!done(Y2R2U_SetSendingV(stream+Y+Y/4,Y/4,W/2,0),47)||!done(Y2R2U_SetReceiving(out,n,W*8*4,0),48))goto yend;
  {u64 t=svcGetSystemTick();if(!done(Y2R2U_StartConversion(),49))goto yend;
   while(svcGetSystemTick()-t<SYSCLOCK_ARM11){if(!done(Y2R2U_IsBusyConversion(&busy),50)||!done(Y2R2U_IsDoneReceiving(&recv),51))goto yend;if(!busy&&recv)break;svcSleepThread(10000);}
   ticks=svcGetSystemTick()-t;}
  if(!busy&&recv){GSPGPU_InvalidateDataCache(out,n+64);pass=guards(out,n)&&writeout(out,n);frames=pass;}
 yend:
  Y2R2U_StopConversion();y2r2Exit();return pass;
 }
 return false;
}
static void run(void){
 FILE *f=fopen(ROOT "request.bin","rb");if(!f)return;
 Job j={0};bool ok=fread(&j,sizeof j,1,f)==1&&j.magic==MAGIC&&j.id&&j.mode<=11;
 if(ok)ok=j.mode==7?(j.count>=1&&j.count<=8):j.count==1;
 /* Copy request to app-owned temporary before deleting mailbox. */
 FILE *tmp=fopen(ROOT "active.bin","wb");
 if(!tmp)ok=false;
 if(ok&&(j.mode==7||j.mode==8)){
  u8 buf[4096];size_t n,total=0;
  while((n=fread(buf,1,sizeof buf,f))){total+=n;if(total>8*(CAP+4)||fwrite(buf,1,n,tmp)!=n){ok=false;break;}}
 }else if(ok&&fgetc(f)!=EOF)ok=false;
 if(tmp)fclose(tmp);fclose(f);remove(ROOT "request.bin");
 last=step=frames=0;ticks=0;
 snprintf(output_path,sizeof output_path,ROOT "output-%lu.bin",(unsigned long)j.id);
 snprintf(trace_path,sizeof trace_path,ROOT "trace-%lu.txt",(unsigned long)j.id);
 remove(output_path);
 if(!ok){status(j,"rejected");remove(ROOT "active.bin");return;}
 logf=fopen(trace_path,"w");status(j,"running");
 if(j.mode<7)ok=pp(j.mode);
 else if(j.mode<9){f=fopen(ROOT "active.bin","rb");ok=f&&codec(j,f);if(f)fclose(f);}
 else ok=aux(j.mode);
 if(logf){fclose(logf);logf=NULL;}
 remove(ROOT "active.bin");status(j,ok?"done":"failed");
 printf("Job %lu mode %lu: %s, frames %lu\n",(unsigned long)j.id,(unsigned long)j.mode,ok?"done":"failed",(unsigned long)frames);
}
int main(void){
 gfxInitDefault();consoleInit(GFX_BOTTOM,NULL);
 mkdir("sdmc:/3ds",0777);mkdir(ROOT,0777);
 remove(ROOT "request.bin");remove(ROOT "active.bin");
 work=linearAlloc(WORK);stream=linearAlloc(CAP+64);out=linearAlloc(Y*4+64);
 if(!work||!stream||!out){status((Job){0},"alloc_failed");goto end;}
 status((Job){0},"ready");printf("MVD Remote Lab v0.2\nSTART: exit\n");
 while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;run();gspWaitForVBlank();}
end:
 if(work)linearFree(work);if(stream)linearFree(stream);if(out)linearFree(out);gfxExit();return 0;
}
