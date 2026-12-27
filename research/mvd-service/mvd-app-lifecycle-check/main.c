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
#define WORK (24*1024*1024)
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
static u8 *plane(u32 bus,u32 va,u32 n){
 u32 base=osConvertVirtToPhys(work),vbase=(u32)osConvertOldLINEARMemToNew(work);
 if(bus<base||n>WORK||bus-base>WORK-n||va!=vbase+(bus-base))return NULL;
 return work+(bus-base);
}
#include "refprobe_fixture.h"
static bool refprobe_feed_format(const u8 *data,u32 n,u32 id,u32 width,u32 height,bool mono){
 if(!n||n>CAP)return false;
 memcpy(stream,data,n);memset(stream+n,0,64);
 unsigned decoded=0;
 for(unsigned k=0;k<32;k++){
  if(R_FAILED(GSPGPU_FlushDataCache(stream,n+64)))return false;
  MVDSTD_ProcessNALUnitOut prog={0};
  u64 t=svcGetSystemTick();
  Result rc=MVDSTD_ProcessNALUnit((u32)osConvertOldLINEARMemToNew(stream),osConvertVirtToPhys(stream),n,id,0,&prog);
  ticks+=svcGetSystemTick()-t;done(rc,60);
  fprintf(logf,"feed id=%lu remaining=%lu size=%lu\n",(unsigned long)id,(unsigned long)prog.remaining_size,(unsigned long)n);
  if(rc==MVD_STATUS_HEADERS_READY){
   MVDSTD_H264Info info={0};
   if(!done(MVDSTD_H264GetInfo(&info),61)||info.width!=width||info.height!=height||info.interlaced_sequence||!!info.monochrome!=mono)return false;
  }else if(rc==MVD_STATUS_PICTURE_DECODED)decoded++;
  else if(rc!=OK&&rc!=MVD_STATUS_STREAM_PROCESSED)return false;
  u32 left=prog.remaining_size;
  if(left>n||(left==n&&rc!=MVD_STATUS_HEADERS_READY))return false;
  if(!left)return decoded==1;
  if(left==n)continue;
  unsigned off=n-left;
  while(off+3<n&&!(stream[off]==0&&stream[off+1]==0&&stream[off+2]==1)){
   if(stream[off])return false;
   off++;
  }
  if(off+3>=n)return decoded==1;
  n-=off;memmove(stream,stream+off,n);memset(stream+n,0,64);
 }
 return false;
}
static bool refprobe_feed_dims(const u8 *data,u32 n,u32 id,u32 width,u32 height){return refprobe_feed_format(data,n,id,width,height,false);}
static bool refprobe_feed(const u8 *data,u32 n,u32 id){return refprobe_feed_dims(data,n,id,W,H);}

static bool snapshot(const char *phase){
 MemInfo m={0};PageInfo pg={0};const u32 base=0x1ed07000;
 Result rc=svcQueryMemory(&m,&pg,base);
 if(R_FAILED(rc)||m.state!=MEMSTATE_IO||!(m.perm&MEMPERM_READ)||m.base_addr!=base||m.size<4096)return false;
 volatile const u32 *r=(volatile const u32*)(uintptr_t)base;
 u32 id=r[0], dec=r[1], pp=r[60];
 fprintf(logf,"phase=%s id=%08lx dec_status=%08lx pp_status=%08lx\n",phase,(unsigned long)id,(unsigned long)dec,(unsigned long)pp);
 fflush(logf);return id==0x67312398;
}
static bool run(void){
 bool opened=false,initialized=false,ready=false,pass=false;
 if(!snapshot("before_open"))goto end;
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),1))goto end;opened=true;
 if(!snapshot("after_open"))goto end;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),2))goto end;initialized=true;
 if(!snapshot("after_initialize"))goto end;
 if(!done(MVDSTD_H264Initialize(1,0,0,0),3))goto end;ready=true;
 if(!snapshot("after_codec_initialize"))goto end;
 for(unsigned i=0;i<2;i++){
  if(!refprobe_feed(i?refprobe_au1:refprobe_au0,i?sizeof(refprobe_au1):sizeof(refprobe_au0),i+1))goto end;
  if(!snapshot(i?"after_decode_P":"after_decode_IDR"))goto end;
  MVDSTD_H264Picture pic={0};Result rc=MVDSTD_H264NextPicture(0,&pic);
  if(rc!=PIC||pic.width!=W||pic.height!=H||pic.output_layout!=MVD_LAYOUT_RASTER||pic.interlaced||pic.field_picture||pic.concealed_macroblocks||pic.picture_id!=i+1)goto end;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,NV);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,NV)))goto end;
  u32 mismatch=0;for(unsigned k=0;k<NV;k++)mismatch+=pixels[k]!=(k<Y?96:((k-Y)&1)?144:112);
  fprintf(logf,"picture=%u mismatches=%lu\n",i,(unsigned long)mismatch);fflush(logf);
  if(mismatch)goto end;
 }
 pass=true;
end:
 if(ready){done(MVDSTD_H264Release(),4);snapshot("after_codec_release");}
 if(initialized){done(MVDSTD_Shutdown(),5);snapshot("after_shutdown");}
 if(opened){mvdstdClose();snapshot("after_close");}
 return pass;
}
int main(void){
 gfxInitDefault();consoleInit(GFX_BOTTOM,NULL);
 mkdir("sdmc:/3ds/mvd-remote-lab",0777);
 logf=fopen("sdmc:/3ds/mvd-remote-lab/lifecycle-check.txt","w");
 if(logf){
  work=linearAlloc(WORK);stream=linearAlloc(CAP+64);
  if(work&&stream){
   for(unsigned i=0;i<2;i++){fprintf(logf,"session=%u\n",i);fflush(logf);if(!run())break;fprintf(logf,"session_pass=%u\n",i);fflush(logf);}
  }else fprintf(logf,"alloc_failed\n");
  if(work)linearFree(work);if(stream)linearFree(stream);
  fclose(logf);
 }
 puts("Lifecycle check complete. START: exit");
 while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;gspWaitForVBlank();}
 gfxExit();return 0;
}
