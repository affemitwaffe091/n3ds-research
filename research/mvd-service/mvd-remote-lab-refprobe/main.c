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
static bool refprobe_arm(bool inject){
 bool opened=false,initialized=false,ready=false,pass=false;
 u8 *first=NULL;
 memset(work,0,WORK);
 if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),62))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),63))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,0),64))goto end;ready=true;
 for(unsigned i=0;i<2;i++){
  if(!refprobe_feed(i?refprobe_au1:refprobe_au0,i?sizeof(refprobe_au1):sizeof(refprobe_au0),i+1))goto end;
  MVDSTD_H264Picture pic={0};
  Result rc=MVDSTD_H264NextPicture(0,&pic);done(rc,65);
  if(rc!=PIC||pic.width!=W||pic.height!=H||pic.output_layout!=MVD_LAYOUT_RASTER||pic.interlaced||pic.field_picture||pic.concealed_macroblocks||pic.picture_id!=i+1||!!pic.is_idr!=(i==0))goto end;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,NV);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,NV)))goto end;
  fprintf(logf,"arm=%u picture=%u offset=%lu y=%u uv=%u,%u\n",inject,i,(unsigned long)(pixels-work),pixels[0],pixels[Y],pixels[Y+1]);
  if(!writeout(pixels,NV))goto end;frames++;
  if(!i){
   first=pixels;
   if(inject){
    /* Only the decoded sample plane of our own completed, retained IDR. */
    memset(first,160,Y);memset(first+Y,128,Y/2);
    if(R_FAILED(GSPGPU_FlushDataCache(first,NV)))goto end;
   }
  }else if(pixels==first)goto end;
 }
 pass=true;
end:
 if(ready)MVDSTD_H264Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool refprobe(void){return refprobe_arm(false)&&refprobe_arm(true);}


#include "codec_probe_fixtures.h"
#define VP6W 320
#define VP6H 240
#define VP6NV (VP6W*VP6H*3/2)
static bool vp6_pop(bool flush){
 for(unsigned k=0;k<12;k++){
  MVDSTD_Vp6Picture pic={0};
  Result rc=MVDSTD_Vp6NextPicture(flush,&pic);done(rc,73);
  if(rc==OK)return true;
  if(rc!=PIC||frames>=8||pic.frame_width!=VP6W||pic.frame_height!=VP6H||pic.output_layout!=MVD_LAYOUT_RASTER||pic.concealed_macroblocks)return false;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,VP6NV);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,VP6NV)))return false;
  fprintf(logf,"VP6 picture %lu offset=%lu intra=%lu golden=%lu\n",(unsigned long)frames,(unsigned long)(pixels-work),(unsigned long)pic.intra,(unsigned long)pic.golden);
  if(!writeout(pixels,VP6NV))return false;
  frames++;
 }
 return false;
}
static bool vp6_probe(unsigned variant){
 bool opened=false,initialized=false,ready=false,pass=false;
 const unsigned char *const *pack=variant?vp61_pack:vp60_pack;
 const unsigned *sizes=variant?vp61_sizes:vp60_sizes;
 memset(work,0,WORK);
 if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),70))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),71))goto end;initialized=true;
 if(!done(MVDSTD_Vp6Initialize(0,6,0),72))goto end;ready=true;
 for(unsigned i=0;i<8;i++){
  unsigned n=sizes[i];if(!n||n>CAP)goto end;
  memcpy(stream,pack[i],n);memset(stream+n,0,64);
  if(R_FAILED(GSPGPU_FlushDataCache(stream,n+64)))goto end;
  bool decoded=false;
  for(unsigned j=0;j<2;j++){
   u64 t=svcGetSystemTick();
   Result rc=MVDSTD_Vp6Decode((u32)osConvertOldLINEARMemToNew(stream),osConvertVirtToPhys(stream),n);
   ticks+=svcGetSystemTick()-t;done(rc,74);
   if(rc==MVD_STATUS_HEADERS_READY){
    MVDSTD_Vp6Info info={0};
    if(j||!done(MVDSTD_Vp6GetInfo(&info),75))goto end;
    fprintf(logf,"VP6 version=%lu profile=%lu width=%lu height=%lu scaled=%lux%lu format=%lu\n",(unsigned long)info.version,(unsigned long)info.profile,(unsigned long)info.frame_width,(unsigned long)info.frame_height,(unsigned long)info.scaled_width,(unsigned long)info.scaled_height,(unsigned long)info.output_format);
    if(info.frame_width!=VP6W||info.frame_height!=VP6H)goto end;
    continue;
   }
   if(rc!=MVD_STATUS_PICTURE_DECODED&&rc!=MVD_STATUS_STREAM_PROCESSED&&rc!=OK)goto end;
   if(!vp6_pop(false))goto end;
   decoded=true;break;
  }
  if(!decoded)goto end;
 }
 pass=vp6_pop(true)&&frames==8;
end:
 if(ready)MVDSTD_Vp6Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool admission_probe(bool mvc){
 bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);
 if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),80))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),81))goto end;initialized=true;
 if(mvc){
  if(!done(MVDSTD_H264Initialize(1,0,0,0),82))goto end;ready=true;
  Result rc=MVDSTD_H264EnableMvc();done(rc,83);
  fprintf(logf,"MVC enable result %08lx\n",(unsigned long)rc);
 }else{
  Result rc=MVDSTD_Vp8Initialize(MVD_VP7,0,6,0);ready=done(rc,84);
  fprintf(logf,"VP7 init result %08lx\n",(unsigned long)rc);
 }
 pass=true; /* API response recorded, not successful decoding. */
end:
 if(ready){if(mvc)MVDSTD_H264Release();else MVDSTD_Vp8Release();}
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool prime_arm(bool inject){
 bool opened=false,initialized=false,ready=false,pass=false;
 u8 *first=NULL;
 memset(work,0,WORK);
 if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),90))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),91))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,0),92))goto end;ready=true;
 for(unsigned i=0;i<2;i++){
  const u8 *p=i?prime_real1:(inject?prime_dummy0:prime_real0);
  unsigned n=i?sizeof(prime_real1):(inject?sizeof(prime_dummy0):sizeof(prime_real0));
  u64 t=svcGetSystemTick(),old=ticks;
  if(!refprobe_feed(p,n,i+1))goto end;
  fprintf(logf,"prime arm=%u frame=%u bytes=%u ipc_ms=%.4f elapsed_ms=%.4f\n",inject,i,n,1000.0*(ticks-old)/SYSCLOCK_ARM11,1000.0*(svcGetSystemTick()-t)/SYSCLOCK_ARM11);
  MVDSTD_H264Picture pic={0};Result rc=MVDSTD_H264NextPicture(0,&pic);done(rc,93);
  if(rc!=PIC||pic.width!=W||pic.height!=H||pic.output_layout!=MVD_LAYOUT_RASTER||pic.interlaced||pic.field_picture||pic.concealed_macroblocks||pic.picture_id!=i+1||!!pic.is_idr!=(i==0))goto end;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,NV);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,NV)))goto end;
  if(!i){
   first=pixels;
   if(!writeout(first,NV))goto end;frames++;
   if(inject){
    /* Exact reference from independent software oracle, then GPU DMA into completed app-owned DPB sample plane. */
    memcpy(out,prime_pixels,NV);
    if(R_FAILED(GSPGPU_FlushDataCache(out,NV))||R_FAILED(GSPGPU_FlushDataCache(first,NV)))goto end;
    t=svcGetSystemTick();
    if(R_FAILED(GX_TextureCopy((u32*)out,0,(u32*)first,0,NV,8)))goto end;
    gspWaitForPPF();
    if(R_FAILED(GSPGPU_InvalidateDataCache(first,NV)))goto end;
    if(memcmp(first,prime_pixels,NV))goto end;
    fprintf(logf,"GPU reference transfer verified bytes=%u time_ms=%.4f\n",NV,1000.0*(svcGetSystemTick()-t)/SYSCLOCK_ARM11);
    if(!writeout(first,NV))goto end;frames++;
   }
  }else{
   if(first==pixels||!writeout(pixels,NV))goto end;
   frames++;
  }
 }
 pass=true;
end:
 if(ready)MVDSTD_H264Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool prime_probe(void){return prime_arm(false)&&prime_arm(true)&&frames==5;}


#include "skip3_fixture.h"
static bool shifted_plane(u8 *src,u8 *dst,unsigned rows){
 /* Two integer-motion regions: x+16 for x=0..47, x-48 for x=48..63.
    PPF gap copy has lengths in 16-byte units. Separate source/destination. */
 if(R_FAILED(GX_TextureCopy((u32*)(src+16),GX_BUFFER_DIM(3,1),(u32*)dst,GX_BUFFER_DIM(3,1),rows*48,12)))return false;
 gspWaitForPPF();
 if(R_FAILED(GX_TextureCopy((u32*)src,GX_BUFFER_DIM(1,3),(u32*)(dst+48),GX_BUFFER_DIM(1,3),rows*16,12)))return false;
 gspWaitForPPF();
 return true;
}
static bool shift_arm(bool inject){
 bool opened=false,initialized=false,ready=false,pass=false;
 u8 *first=NULL;
 memset(work,0,WORK);
 if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),100))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),101))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,0),102))goto end;ready=true;
 for(unsigned i=0;i<3;i++){
  const u8 *p=i==0?prime_real0:i==1?skip3_1:skip3_2;
  unsigned n=i==0?sizeof(prime_real0):i==1?sizeof(skip3_1):sizeof(skip3_2);
  if(!refprobe_feed(p,n,i+1))goto end;
  MVDSTD_H264Picture pic={0};Result rc=MVDSTD_H264NextPicture(0,&pic);done(rc,103);
  if(rc!=PIC||pic.width!=W||pic.height!=H||pic.output_layout!=MVD_LAYOUT_RASTER||pic.interlaced||pic.field_picture||pic.concealed_macroblocks||pic.picture_id!=i+1||!!pic.is_idr!=(i==0))goto end;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,NV);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,NV)))goto end;
  fprintf(logf,"shift arm=%u frame=%u offset=%lu\n",inject,i,(unsigned long)(pixels-work));
  if(!writeout(pixels,NV))goto end;frames++;
  if(i==0){first=pixels;if(memcmp(first,prime_pixels,NV))goto end;}
  if(i==1&&inject){
   if(pixels==first||R_FAILED(GSPGPU_InvalidateDataCache(first,NV))||memcmp(first,prime_pixels,NV)||memcmp(pixels,prime_pixels,NV))goto end;
   if(R_FAILED(GSPGPU_FlushDataCache(first,NV))||R_FAILED(GSPGPU_FlushDataCache(pixels,NV)))goto end;
   u64 t=svcGetSystemTick();
   if(!shifted_plane(first,pixels,H)||!shifted_plane(first+Y,pixels+Y,H/2))goto end;
   if(R_FAILED(GSPGPU_InvalidateDataCache(pixels,NV)))goto end;
   unsigned mismatches=0;
   for(unsigned k=0;k<NV;k++)mismatches+=pixels[k]!=prime_pixels[(k&~63u)+((k+16)&63u)];
   fprintf(logf,"shift PPF mismatches=%u time_ms=%.4f\n",mismatches,1000.0*(svcGetSystemTick()-t)/SYSCLOCK_ARM11);
   if(mismatches||!writeout(pixels,NV))goto end;
   frames++;
  }
 }
 pass=true;
end:
 if(ready)MVDSTD_H264Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool shift_probe(void){return shift_arm(false)&&shift_arm(true)&&frames==7;}


#include "fullshift_fixture.h"
#define FSW 1920u
#define FSH 1088u
#define FSY (FSW*FSH)
#define FSNV (FSY*3/2)
#define FSTRIDE (FSW*4)
static u32 fs_hash(const u8 *p,u32 n){u32 h=2166136261u;for(u32 i=0;i<n;i++)h=(h^p[i])*16777619u;return h;}
static bool fs_shift(u8 *src,u8 *dst,unsigned rows){
 if(R_FAILED(GX_TextureCopy((u32*)(src+64),GX_BUFFER_DIM(476,4),(u32*)dst,GX_BUFFER_DIM(476,4),rows*(FSTRIDE-64),12)))return false;
 gspWaitForPPF();
 if(R_FAILED(GX_TextureCopy((u32*)src,GX_BUFFER_DIM(4,476),(u32*)(dst+FSTRIDE-64),GX_BUFFER_DIM(4,476),rows*64,12)))return false;
 gspWaitForPPF();
 return true;
}
static bool fs_arm(bool inject){
 bool opened=false,initialized=false,ready=false,pass=false;
 u8 *first=NULL;
 memset(work,0,WORK);
 if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),110))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),111))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,MVD_REFERENCE_TILED),112))goto end;ready=true;
 for(unsigned i=0;i<3;i++){
  const u8 *p=i==0?fullshift_0:i==1?fullshift_1:fullshift_2;
  unsigned n=i==0?sizeof(fullshift_0):i==1?sizeof(fullshift_1):sizeof(fullshift_2);
  u64 t=ticks;
  if(!refprobe_feed_dims(p,n,i+1,FSW,FSH))goto end;
  fprintf(logf,"full shift arm=%u frame=%u decode_ipc_ms=%.4f\n",inject,i,1000.0*(ticks-t)/SYSCLOCK_ARM11);
  MVDSTD_H264Picture pic={0};Result rc=MVDSTD_H264NextPicture(0,&pic);done(rc,113);
  if(rc!=PIC||pic.width!=FSW||pic.height!=FSH||pic.output_layout!=MVD_LAYOUT_TILED_8X4||pic.interlaced||pic.field_picture||pic.concealed_macroblocks||pic.picture_id!=i+1||!!pic.is_idr!=(i==0))goto end;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,FSNV);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,FSNV)))goto end;
  u32 hash=fs_hash(pixels,FSNV),expected=inject&&i==2?fullshift_shift_hash:fullshift_hashes[i];
  fprintf(logf,"full shift offset=%lu hash=%08lx expected=%08lx\n",(unsigned long)(pixels-work),(unsigned long)hash,(unsigned long)expected);
  if(hash!=expected||!writeout((u8*)&hash,4))goto end;frames++;
  if(i==0)first=pixels;
  if(i==1&&inject){
   if(!first||pixels==first||((uintptr_t)first&15)||((uintptr_t)pixels&15))goto end;
   if(!((first+FSNV<=pixels)||(pixels+FSNV<=first)))goto end;
   if(R_FAILED(GSPGPU_InvalidateDataCache(first,FSNV))||fs_hash(first,FSNV)!=fullshift_hashes[0])goto end;
   if(R_FAILED(GSPGPU_FlushDataCache(first,FSNV))||R_FAILED(GSPGPU_FlushDataCache(pixels,FSNV)))goto end;
   t=svcGetSystemTick();
   if(!fs_shift(first,pixels,FSH/4)||!fs_shift(first+FSY,pixels+FSY,FSH/8))goto end;
   u64 x=svcGetSystemTick()-t;
   if(R_FAILED(GSPGPU_InvalidateDataCache(pixels,FSNV)))goto end;
   unsigned mismatches=0;
   for(u32 k=0;k<FSNV;k++){u32 row=k/FSTRIDE*FSTRIDE,off=k%FSTRIDE;mismatches+=pixels[k]!=first[row+(off+64)%FSTRIDE];}
   hash=fs_hash(pixels,FSNV);
   fprintf(logf,"full PPF copy_ms=%.4f mismatches=%u hash=%08lx expected=%08lx\n",1000.0*x/SYSCLOCK_ARM11,mismatches,(unsigned long)hash,(unsigned long)fullshift_shift_hash);
   if(mismatches||hash!=fullshift_shift_hash||!writeout((u8*)&hash,4))goto end;
   frames++;
  }
 }
 pass=true;
end:
 if(ready)MVDSTD_H264Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool fullshift_probe(void){return fs_arm(false)&&fs_arm(true)&&frames==7;}
static bool high10_probe(void){
 bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);
 if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),120))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),121))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,0),122))goto end;ready=true;
 bool accepted=refprobe_feed(high10_au,sizeof(high10_au),1);
 fprintf(logf,"High10 feed accepted=%u last=%08lx\n",accepted,(unsigned long)last);
 if(accepted){
  MVDSTD_H264Picture pic={0};Result rc=MVDSTD_H264NextPicture(0,&pic);done(rc,123);
  fprintf(logf,"High10 pop rc=%08lx dimensions=%lux%lu concealed=%lu layout=%u; sample layout unqualified, bounded NV12-sized capture\n",(unsigned long)rc,(unsigned long)pic.width,(unsigned long)pic.height,(unsigned long)pic.concealed_macroblocks,pic.output_layout);
  if(rc==PIC&&pic.width==W&&pic.height==H&&!pic.interlaced&&!pic.field_picture&&!pic.concealed_macroblocks&&pic.output_layout==MVD_LAYOUT_RASTER){
   u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,NV);
   if(pixels&&R_SUCCEEDED(GSPGPU_InvalidateDataCache(pixels,NV))&&writeout(pixels,NV))frames=1;
  }
 }
 pass=true;
end:
 if(ready)MVDSTD_H264Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}


#include "v08_fixture.h"
#include "v09_fixture.h"
typedef struct {unsigned w,h;const unsigned char *const *pack;const unsigned *sizes;const u32 *hashes;unsigned count;} VpCase;
static const VpCase vp_cases[]={
 {1280,720,v720_pack,v720_sizes,v720_hashes,8},
 {1920,1088,v1088_pack,v1088_sizes,v1088_hashes,8},
 {64,64,v1_pack,v1_sizes,v1_hashes,8},
 {64,64,v2_pack,v2_sizes,v2_hashes,8},
 {64,64,v3_pack,v3_sizes,v3_hashes,8},
 {848,480,v48060_pack,v48060_sizes,v48060_hashes,32},
 {1280,720,v72060_pack,v72060_sizes,v72060_hashes,32}
};
static bool vpbig_pop(const VpCase *v,bool flush,bool tiled){
 for(unsigned k=0;k<12;k++){
  MVDSTD_Vp8Picture p={0};Result r=MVDSTD_Vp8NextPicture(flush,&p);done(r,131);
  if(r==OK)return true;
  fprintf(logf,"VP8 pop dimensions=%lux%lu stored=%lux%lu stride=%lu/%lu layout=%u concealed=%lu\n",(unsigned long)p.coded_width,(unsigned long)p.coded_height,(unsigned long)p.frame_width,(unsigned long)p.frame_height,(unsigned long)p.luma_stride,(unsigned long)p.chroma_stride,p.output_layout,(unsigned long)p.concealed_macroblocks);
  if(r!=PIC||frames>=v->count||p.coded_width!=v->w||p.coded_height!=v->h||p.frame_width!=v->w||p.frame_height!=v->h||p.luma_stride!=v->w||p.chroma_stride!=v->w||p.concealed_macroblocks||p.output_layout!=(tiled?MVD_LAYOUT_TILED_8X4:MVD_LAYOUT_RASTER))return false;
  unsigned y=v->w*v->h;
  u8 *l=plane(p.luma_bus_address,p.luma_vaddr,y),*c=plane(p.chroma_bus_address,p.chroma_vaddr,y/2);
  if(!l||!c||R_FAILED(GSPGPU_InvalidateDataCache(l,y))||R_FAILED(GSPGPU_InvalidateDataCache(c,y/2)))return false;
  u32 hash=2166136261u;
  if(!tiled){hash=fs_hash(l,y);for(unsigned j=0;j<y/2;j++)hash=(hash^c[j])*16777619u;}
  else {
   for(unsigned k=0;k<2;k++){
    const u8 *p=k?c:l;unsigned rows=k?v->h/2:v->h;
    for(unsigned yy=0;yy<rows;yy++)for(unsigned xx=0;xx<v->w;xx++){
     unsigned off=(yy/4)*v->w*4+(xx/8)*32+(yy%4)*8+xx%8;
     hash=(hash^p[off])*16777619u;
    }
   }
  }
  fprintf(logf,"VP8 frame=%lu hash=%08lx expected=%08lx\n",(unsigned long)frames,(unsigned long)hash,(unsigned long)v->hashes[frames]);
  if(!writeout((u8*)&hash,4))return false;
  if(hash!=v->hashes[frames])return false;
  frames++;
 }
 return false;
}
static bool vpbig_mode(unsigned which,bool tiled,unsigned buffers){
 const VpCase *v=&vp_cases[which];bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),132))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),133))goto end;initialized=true;
 if(!done(MVDSTD_Vp8Initialize(MVD_VP8,0,buffers,tiled?MVD_REFERENCE_TILED:0),134))goto end;ready=true;
 for(unsigned i=0;i<v->count;i++){
  unsigned n=v->sizes[i];if(!n||n>CAP)goto end;
  memcpy(stream,v->pack[i],n);memset(stream+n,0,64);
  if(R_FAILED(GSPGPU_FlushDataCache(stream,n+64)))goto end;
  MVDSTD_Vp8Input in={.stream_vaddr=(u32)osConvertOldLINEARMemToNew(stream),.stream_bus_address=osConvertVirtToPhys(stream),.size=n};
  bool completed=false;
  for(unsigned j=0;j<2;j++){
   u64 t=svcGetSystemTick();Result rc=MVDSTD_Vp8Decode(&in);u64 dt=svcGetSystemTick()-t;ticks+=dt;done(rc,135);
   fprintf(logf,"VP8 decode frame=%u bytes=%u ipc_ms=%.4f\n",i,n,1000.0*dt/SYSCLOCK_ARM11);
   if(rc==MVD_STATUS_HEADERS_READY){
    MVDSTD_Vp8Info inf={0};if(j||!done(MVDSTD_Vp8GetInfo(&inf),136))goto end;
    fprintf(logf,"VP8 info version=%lu profile=%lu coded=%lux%lu stored=%lux%lu\n",(unsigned long)inf.version,(unsigned long)inf.profile,(unsigned long)inf.coded_width,(unsigned long)inf.coded_height,(unsigned long)inf.frame_width,(unsigned long)inf.frame_height);
    if(inf.coded_width!=v->w||inf.coded_height!=v->h)goto end;
    continue;
   }
   if(rc!=MVD_STATUS_PICTURE_DECODED&&rc!=MVD_STATUS_STREAM_PROCESSED&&rc!=OK)goto end;
   if(!vpbig_pop(v,false,tiled))goto end;completed=true;break;
  }
  if(!completed)goto end;
 }
 pass=vpbig_pop(v,true,tiled)&&frames==v->count;
end:
 if(ready)MVDSTD_Vp8Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool vpbig(unsigned which){return vpbig_mode(which,false,6);}
static bool hi10_chain(void){
 bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),140))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),141))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,0),142))goto end;ready=true;
 for(unsigned i=0;i<12;i++){
  if(!refprobe_feed(hi10chain_pack[i],hi10chain_sizes[i],i+1))goto end;
  MVDSTD_H264Picture pic={0};Result rc=MVDSTD_H264NextPicture(0,&pic);done(rc,143);
  if(rc!=PIC||pic.width!=W||pic.height!=H||pic.output_layout!=MVD_LAYOUT_RASTER||pic.interlaced||pic.field_picture||pic.concealed_macroblocks||pic.picture_id!=i+1)goto end;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,NV);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,NV))||!writeout(pixels,NV))goto end;
  frames++;
 }
 pass=frames==12;
end:
 if(ready)MVDSTD_H264Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}


static bool vp_pp_probe(bool linked,bool big,bool full){
 const VpCase *v=&vp_cases[full?1:big?0:2];
 unsigned ow=big?320:64,oh=big?176:64,sz=ow*oh*2;
 bool opened=false,initialized=false,ready=false,ppready=false,attached=false,pass=false;
 u8 *dst=linearAlloc(sz+64);
 if(!dst)return false;
 MVDSTD_Config c={0};
 c.input_type=MVD_INPUT_YUV420SP;c.inwidth=v->w;c.inheight=v->h;
 c.output_type=MVD_OUTPUT_YUYV422;c.outwidth=ow;c.outheight=oh;
 c.physaddr_outdata0=osConvertVirtToPhys(dst);
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),150))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),151))goto end;initialized=true;
 if(!done(MVDSTD_Vp8Initialize(MVD_VP8,0,6,0),152))goto end;ready=true;
 if(!done(MVDSTD_PpInitialize(),153))goto end;ppready=true;
 if(linked){if(!done(MVDSTD_PpEnableCombinedMode(MVD_PP_VP8),154))goto end;attached=true;}
 for(unsigned i=0;i<8;i++){
  unsigned n=v->sizes[i];if(!n||n>CAP)goto end;
  memcpy(stream,v->pack[i],n);memset(stream+n,0,64);
  memset(dst,0xa5,sz+64);
  if(R_FAILED(GSPGPU_FlushDataCache(stream,n+64))||R_FAILED(GSPGPU_FlushDataCache(dst,sz+64)))goto end;
  MVDSTD_Vp8Input in={.stream_vaddr=(u32)osConvertOldLINEARMemToNew(stream),.stream_bus_address=osConvertVirtToPhys(stream),.size=n};
  bool completed=false;
  for(unsigned j=0;j<2;j++){
   u64 t=svcGetSystemTick();Result rc=MVDSTD_Vp8Decode(&in);u64 dt=svcGetSystemTick()-t;ticks+=dt;done(rc,155);
   fprintf(logf,"VP8 PP linked=%u frame=%u decode_ms=%.4f\n",linked,i,1000.0*dt/SYSCLOCK_ARM11);
   if(rc==MVD_STATUS_HEADERS_READY){
    MVDSTD_Vp8Info inf={0};
    if(j||!done(MVDSTD_Vp8GetInfo(&inf),156)||inf.coded_width!=v->w||inf.coded_height!=v->h)goto end;
    if(linked&&!done(MVDSTD_SetConfig(&c),157))goto end;
    continue;
   }
   if(rc!=MVD_STATUS_PICTURE_DECODED)goto end;
   completed=true;break;
  }
  if(!completed)goto end;
  MVDSTD_Vp8Picture pic={0};
  u64 t=svcGetSystemTick();Result rc=MVDSTD_Vp8NextPicture(false,&pic);u64 dt=svcGetSystemTick()-t;ticks+=dt;done(rc,158);
  fprintf(logf,"VP8 PP pop_ms=%.4f\n",1000.0*dt/SYSCLOCK_ARM11);
  if(rc!=PIC||pic.coded_width!=v->w||pic.coded_height!=v->h||pic.frame_width!=v->w||pic.frame_height!=v->h||pic.luma_stride!=v->w||pic.chroma_stride!=v->w||pic.concealed_macroblocks||pic.output_layout!=MVD_LAYOUT_RASTER)goto end;
  if(!linked){
   unsigned y=v->w*v->h;
   u8 *l=plane(pic.luma_bus_address,pic.luma_vaddr,y),*ch=plane(pic.chroma_bus_address,pic.chroma_vaddr,y/2);
   if(!l||!ch)goto end;
   c.physaddr_colorconv_indata=pic.luma_bus_address;c.input_cb_bus_address=pic.chroma_bus_address;
   if(!done(MVDSTD_SetConfig(&c),159))goto end;
  }
  t=svcGetSystemTick();rc=MVDSTD_PpGetResult();dt=svcGetSystemTick()-t;ticks+=dt;
  if(!done(rc,160))goto end;
  fprintf(logf,"VP8 PP result_ms=%.4f\n",1000.0*dt/SYSCLOCK_ARM11);
  if(R_FAILED(GSPGPU_InvalidateDataCache(dst,sz+64))||!guards(dst,sz))goto end;
  bool changed=false;for(unsigned k=0;k<sz;k++)if(dst[k]!=0xa5){changed=true;break;}
  if(!changed){fprintf(logf,"PP output unchanged\n");goto end;}
  u32 hash=fs_hash(dst,sz);
  fprintf(logf,"VP8 PP output=%u hash=%08lx\n",i,(unsigned long)hash);
  if(!writeout(dst,sz))goto end;frames++;
 }
 pass=frames==8;
end:
 if(attached)MVDSTD_PpDisableCombinedMode();
 if(ppready)MVDSTD_PpRelease();
 if(ready)MVDSTD_Vp8Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 linearFree(dst);
 return pass;
}


#include "v011_fixture.h"
static bool mono_probe(void){
 bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),170))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),171))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,0),172))goto end;ready=true;
 for(unsigned i=0;i<8;i++){
  if(!refprobe_feed_format(mono_pack[i],mono_sizes[i],i+1,W,H,true))goto end;
  if(!i){MVDSTD_H264Info inf={0};if(!done(MVDSTD_H264GetInfo(&inf),173)||!inf.monochrome)goto end;
   fprintf(logf,"mono=%lu format=%lu full_range=%lu\n",(unsigned long)inf.monochrome,(unsigned long)inf.output_format,(unsigned long)inf.video_range);}
  MVDSTD_H264Picture pic={0};Result rc=MVDSTD_H264NextPicture(0,&pic);done(rc,174);
  if(rc!=PIC||pic.width!=W||pic.height!=H||pic.output_layout!=MVD_LAYOUT_RASTER||pic.interlaced||pic.field_picture||pic.concealed_macroblocks||pic.picture_id!=i+1)goto end;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,Y);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,Y))||!writeout(pixels,Y))goto end;
  frames++;
 }
 pass=frames==8;
end:
 if(ready)MVDSTD_H264Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}


static bool vp_pp_drain(const VpCase *v,u8 *dst,unsigned sz,bool flush){
 for(unsigned k=0;k<9;k++){
  MVDSTD_Vp8Picture pic={0};u64 t=svcGetSystemTick();
  Result rc=MVDSTD_Vp8NextPicture(flush,&pic);ticks+=svcGetSystemTick()-t;done(rc,180);
  if(rc==OK)return true;
  if(rc!=PIC||frames>=8||pic.coded_width!=v->w||pic.coded_height!=v->h||pic.concealed_macroblocks)return false;
  t=svcGetSystemTick();rc=MVDSTD_PpGetResult();ticks+=svcGetSystemTick()-t;
  if(!done(rc,181)||R_FAILED(GSPGPU_InvalidateDataCache(dst,sz+64))||!guards(dst,sz))return false;
  bool changed=false;for(unsigned i=0;i<sz;i++)if(dst[i]!=0xa5){changed=true;break;}
  if(!changed)return false;
  fprintf(logf,"delayed PP picture=%lu hash=%08lx\n",(unsigned long)frames,(unsigned long)fs_hash(dst,sz));
  if(!writeout(dst,sz))return false;frames++;
 }
 return false;
}
static bool vp_pp_delayed(bool full){
 const VpCase *v=&vp_cases[full?1:0];unsigned sz=320*176*2;
 bool opened=false,initialized=false,ready=false,ppready=false,attached=false,pass=false;
 u8 *dst=linearAlloc(sz+64);if(!dst)return false;
 memset(dst,0xa5,sz+64);if(R_FAILED(GSPGPU_FlushDataCache(dst,sz+64)))goto end;
 MVDSTD_Config c={0};
 c.input_type=MVD_INPUT_YUV420SP;c.inwidth=v->w;c.inheight=v->h;
 c.output_type=MVD_OUTPUT_YUYV422;c.outwidth=320;c.outheight=176;c.physaddr_outdata0=osConvertVirtToPhys(dst);
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),182))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),183))goto end;initialized=true;
 if(!done(MVDSTD_Vp8Initialize(MVD_VP8,0,6,0),184))goto end;ready=true;
 if(!done(MVDSTD_PpInitialize(),185))goto end;ppready=true;
 if(!done(MVDSTD_PpEnableCombinedMode(MVD_PP_VP8),186))goto end;attached=true;
 for(unsigned i=0;i<8;i++){
  unsigned n=v->sizes[i];if(!n||n>CAP)goto end;
  memcpy(stream,v->pack[i],n);memset(stream+n,0,64);
  if(R_FAILED(GSPGPU_FlushDataCache(stream,n+64)))goto end;
  MVDSTD_Vp8Input in={.stream_vaddr=(u32)osConvertOldLINEARMemToNew(stream),.stream_bus_address=osConvertVirtToPhys(stream),.size=n};
  bool completed=false;
  for(unsigned j=0;j<2;j++){
   u64 t=svcGetSystemTick();Result rc=MVDSTD_Vp8Decode(&in);ticks+=svcGetSystemTick()-t;done(rc,187);
   if(rc==MVD_STATUS_HEADERS_READY){
    MVDSTD_Vp8Info inf={0};if(j||!done(MVDSTD_Vp8GetInfo(&inf),188)||inf.coded_width!=v->w||inf.coded_height!=v->h||!done(MVDSTD_SetConfig(&c),189))goto end;
    continue;
   }
   if(rc!=MVD_STATUS_PICTURE_DECODED)goto end;
   completed=true;break;
  }
  if(!completed||!vp_pp_drain(v,dst,sz,false))goto end;
  fprintf(logf,"after packet %u outputs=%lu\n",i,(unsigned long)frames);
 }
 pass=vp_pp_drain(v,dst,sz,true)&&frames==8;
end:
 if(attached)MVDSTD_PpDisableCombinedMode();
 if(ppready)MVDSTD_PpRelease();
 if(ready)MVDSTD_Vp8Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 linearFree(dst);
 return pass;
}


static bool pp_geometry(unsigned mode){
 bool opened=false,initialized=false,ready=false,pass=false;
 unsigned ow=mode==42?32:64,oh=ow,n=ow*oh*2;
 u8 *src=work,*dst=work+0x10000;
 memset(src,0,NV+64);memset(dst,0xa5,n+64);
 for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++)src[y*W+x]=16+((x*3+y*5)%220);
 for(unsigned y=0;y<H/2;y++)for(unsigned x=0;x<W/2;x++){
  u8 u=64+(x*3)%128,v=64+(y*3)%128;
  if(mode==41){src[Y+y*W/2+x]=u;src[Y+Y/4+y*W/2+x]=v;}
  else {src[Y+y*W+x*2]=u;src[Y+y*W+x*2+1]=v;}
 }
 if(R_FAILED(GSPGPU_FlushDataCache(src,NV+64))||R_FAILED(GSPGPU_FlushDataCache(dst,n+64)))goto end;
 if(!done(mvdstdOpen(),190))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),191))goto end;initialized=true;
 if(!done(MVDSTD_PpInitialize(),192))goto end;ready=true;
 MVDSTD_Config c={0};
 c.input_type=mode==41?(MVDSTD_InputFormat)MVD_PIX_YUV420P:MVD_INPUT_YUV420SP;
 c.inwidth=W;c.inheight=H;c.physaddr_colorconv_indata=osConvertVirtToPhys(src);
 c.input_cb_bus_address=osConvertVirtToPhys(src+Y);
 if(mode==41)c.input_cr_bus_address=osConvertVirtToPhys(src+Y+Y/4);
 c.output_type=MVD_OUTPUT_YUYV422;c.outwidth=ow;c.outheight=oh;c.physaddr_outdata0=osConvertVirtToPhys(dst);
 if(mode==42){c.enable_cropping=1;c.input_crop_x_pos=16;c.input_crop_y_pos=16;c.input_crop_width=32;c.input_crop_height=32;}
 if(mode==43)c.rotation=3;
 if(mode==44)c.rotation=4;
 if(!done(MVDSTD_SetConfig(&c),193))goto end;
 u64 t=svcGetSystemTick();Result rc=MVDSTD_PpGetResult();ticks=svcGetSystemTick()-t;
 if(!done(rc,194)||R_FAILED(GSPGPU_InvalidateDataCache(dst,n+64))||!guards(dst,n))goto end;
 bool changed=false;for(unsigned i=0;i<n;i++)if(dst[i]!=0xa5){changed=true;break;}
 if(!changed||!writeout(dst,n))goto end;
 frames=1;pass=true;
end:
 if(ready)MVDSTD_PpRelease();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}


#include "v013_fixture.h"
typedef struct {unsigned w,h;const unsigned char *const *pack;const unsigned *sizes;const u32 *hashes;} HCase;
static const HCase h_cases[]={
 {848,480,h480c_pack,h480c_sizes,h480c_hashes},
 {848,480,h480v_pack,h480v_sizes,h480v_hashes},
 {1280,720,h720c_pack,h720c_sizes,h720c_hashes},
 {1280,720,h720v_pack,h720v_sizes,h720v_hashes},
 {1280,720,h720w_pack,h720w_sizes,h720w_hashes},
 {1920,1088,h1088c_pack,h1088c_sizes,h1088c_hashes},
 {1920,1088,h1088v_pack,h1088v_sizes,h1088v_hashes}
};
static bool h_matrix(unsigned which,bool tiled){
 const HCase *v=&h_cases[which];unsigned y=v->w*v->h,nv=y+y/2;
 bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),200))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),201))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,tiled?MVD_REFERENCE_TILED:0),202))goto end;ready=true;
 for(unsigned i=0;i<16;i++){
  u64 t=ticks;
  if(!refprobe_feed_dims(v->pack[i],v->sizes[i],i+1,v->w,v->h))goto end;
  fprintf(logf,"H matrix frame=%u bytes=%u ipc_ms=%.4f\n",i,v->sizes[i],1000.0*(ticks-t)/SYSCLOCK_ARM11);
  MVDSTD_H264Picture pic={0};Result rc=MVDSTD_H264NextPicture(0,&pic);done(rc,203);
  if(rc!=PIC||pic.width!=v->w||pic.height!=v->h||pic.output_layout!=(tiled?MVD_LAYOUT_TILED_8X4:MVD_LAYOUT_RASTER)||pic.interlaced||pic.field_picture||pic.concealed_macroblocks||pic.picture_id!=i+1)goto end;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,nv);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,nv)))goto end;
  u32 hash=2166136261u;
  if(!tiled)hash=fs_hash(pixels,nv);
  else for(unsigned k=0;k<2;k++){
   u8 *p=pixels+(k?y:0);unsigned rows=k?v->h/2:v->h;
   for(unsigned yy=0;yy<rows;yy++)for(unsigned xx=0;xx<v->w;xx++){
    unsigned off=(yy/4)*v->w*4+(xx/8)*32+(yy%4)*8+xx%8;
    hash=(hash^p[off])*16777619u;
   }
  }
  fprintf(logf,"H matrix hash=%08lx expected=%08lx\n",(unsigned long)hash,(unsigned long)v->hashes[i]);
  if(!writeout((u8*)&hash,4)||hash!=v->hashes[i])goto end;
  frames++;
 }
 pass=frames==16;
end:
 if(ready)MVDSTD_H264Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}


#include "v014_fixture.h"
typedef struct {unsigned w,h,count;const unsigned char *const *pack;const unsigned *sizes;const u32 *hashes;} LimitCase;
static const LimitCase limit_cases[]={
 {1920,1440,4,tall_pack,tall_sizes,tall_hashes},
 {2048,1088,4,wide_pack,wide_sizes,wide_hashes},
 {2560,720,4,ultrawide_pack,ultrawide_sizes,ultrawide_hashes},
 {64,64,24,refs16_pack,refs16_sizes,refs16_hashes},
 {1280,720,8,hi720_pack,hi720_sizes,hi720_hashes}
};
static bool limit_probe(unsigned which){
 const LimitCase *v=&limit_cases[which];unsigned y=v->w*v->h,nv=y+y/2;
 bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),210))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),211))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,0),212))goto end;ready=true;
 for(unsigned i=0;i<v->count;i++){
  u64 t=ticks;
  if(!refprobe_feed_dims(v->pack[i],v->sizes[i],i+1,v->w,v->h))goto end;
  fprintf(logf,"limit frame=%u bytes=%u ipc_ms=%.4f\n",i,v->sizes[i],1000.0*(ticks-t)/SYSCLOCK_ARM11);
  if(!i){MVDSTD_H264Info inf={0};if(!done(MVDSTD_H264GetInfo(&inf),213))goto end;
   fprintf(logf,"limit info %lux%lu buffers=%lu crop=%lux%lu\n",(unsigned long)inf.width,(unsigned long)inf.height,(unsigned long)inf.picture_buffer_count,(unsigned long)inf.crop_width,(unsigned long)inf.crop_height);}
  MVDSTD_H264Picture pic={0};Result rc=MVDSTD_H264NextPicture(0,&pic);done(rc,214);
  if(rc!=PIC||pic.width!=v->w||pic.height!=v->h||pic.output_layout!=MVD_LAYOUT_RASTER||pic.interlaced||pic.field_picture||pic.concealed_macroblocks||pic.picture_id!=i+1)goto end;
  u8 *pixels=plane(pic.output_bus_address,pic.output_vaddr,nv);
  if(!pixels||R_FAILED(GSPGPU_InvalidateDataCache(pixels,nv)))goto end;
  u32 hash=fs_hash(pixels,nv);
  fprintf(logf,"limit hash=%08lx expected=%08lx\n",(unsigned long)hash,(unsigned long)v->hashes[i]);
  if(which==4){
   /* Sample each 16th full row from Y and UV, retain all horizontal detail. */
   for(unsigned k=0;k<2;k++){
    unsigned rows=k?v->h/2:v->h;u8 *p=pixels+(k?y:0);
    for(unsigned r=0;r<rows;r+=16)if(!writeout(p+r*v->w,v->w))goto end;
   }
  }else if(!writeout((u8*)&hash,4)||hash!=v->hashes[i])goto end;
  frames++;
 }
 pass=frames==v->count;
end:
 if(ready)MVDSTD_H264Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool web_large(bool tall){
 unsigned w=1920,h=tall?1440:1088,y=w*h,n=tall?sizeof(web1440_data):sizeof(web1088_data);
 const u8 *data=tall?web1440_data:web1088_data;u32 expected=tall?web1440_hash:web1088_hash;
 bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),220))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),221))goto end;initialized=true;
 if(!done(MVDSTD_Vp8Initialize(MVD_WEBP,0,1,0),222))goto end;ready=true;
 memcpy(stream,data,n);memset(stream+n,0,64);
 if(R_FAILED(GSPGPU_FlushDataCache(stream,n+64)))goto end;
 MVDSTD_Vp8Input in={.stream_vaddr=(u32)osConvertOldLINEARMemToNew(stream),.stream_bus_address=osConvertVirtToPhys(stream),.size=n};
 for(unsigned k=0;k<2;k++){
  u64 t=svcGetSystemTick();Result rc=MVDSTD_Vp8Decode(&in);ticks+=svcGetSystemTick()-t;done(rc,223);
  if(rc==MVD_STATUS_HEADERS_READY){
   MVDSTD_Vp8Info inf={0};if(k||!done(MVDSTD_Vp8GetInfo(&inf),224)||inf.coded_width!=w||inf.coded_height!=h)goto end;
   continue;
  }
  if(rc!=MVD_STATUS_PICTURE_DECODED)goto end;
  MVDSTD_Vp8Picture pic={0};rc=MVDSTD_Vp8NextPicture(true,&pic);done(rc,225);
  if(rc!=PIC||pic.coded_width!=w||pic.coded_height!=h||pic.frame_width!=w||pic.frame_height!=h||pic.luma_stride!=w||pic.chroma_stride!=w||pic.concealed_macroblocks||pic.output_layout!=MVD_LAYOUT_RASTER)goto end;
  u8 *l=plane(pic.luma_bus_address,pic.luma_vaddr,y),*c=plane(pic.chroma_bus_address,pic.chroma_vaddr,y/2);
  if(!l||!c||R_FAILED(GSPGPU_InvalidateDataCache(l,y))||R_FAILED(GSPGPU_InvalidateDataCache(c,y/2)))goto end;
  u32 hash=fs_hash(l,y);for(unsigned i=0;i<y/2;i++)hash=(hash^c[i])*16777619u;
  fprintf(logf,"WebP %ux%u hash=%08lx expected=%08lx\n",w,h,(unsigned long)hash,(unsigned long)expected);
  if(!writeout((u8*)&hash,4)||hash!=expected)goto end;
  frames=1;pass=true;break;
 }
end:
 if(ready)MVDSTD_Vp8Release();
 if(initialized)MVDSTD_Shutdown();
 if(opened)mvdstdClose();
 return pass;
}
static bool headers4k(void){
 bool opened=false,initialized=false,ready=false,pass=false;
 memset(work,0,WORK);if(R_FAILED(GSPGPU_FlushDataCache(work,WORK)))goto end;
 if(!done(mvdstdOpen(),230))goto end;opened=true;
 if(!done(MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WORK),231))goto end;initialized=true;
 if(!done(MVDSTD_H264Initialize(1,0,0,0),232))goto end;ready=true;
 unsigned n=sizeof(fourk_headers);memcpy(stream,fourk_headers,n);memset(stream+n,0,64);
 if(R_FAILED(GSPGPU_FlushDataCache(stream,n+64)))goto end;
 MVDSTD_ProcessNALUnitOut prog={0};u64 t=svcGetSystemTick();
 Result rc=MVDSTD_ProcessNALUnit((u32)osConvertOldLINEARMemToNew(stream),osConvertVirtToPhys(stream),n,1,0,&prog);
 ticks+=svcGetSystemTick()-t;done(rc,233);
 fprintf(logf,"4K parameter sets only result=%08lx remaining=%lu; no picture submitted\n",(unsigned long)rc,(unsigned long)prog.remaining_size);
 pass=true;
end:
 if(ready)MVDSTD_H264Release();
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
 Job j={0};bool ok=fread(&j,sizeof j,1,f)==1&&j.magic==MAGIC&&j.id&&j.mode<=68;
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
 else if(j.mode==12)ok=refprobe();
 else if(j.mode==13||j.mode==14)ok=vp6_probe(j.mode==14);
 else if(j.mode==15||j.mode==16)ok=admission_probe(j.mode==16);
 else if(j.mode==17)ok=prime_probe();
 else if(j.mode==18)ok=shift_probe();
 else if(j.mode==19)ok=fullshift_probe();
 else if(j.mode==20)ok=high10_probe();
 else if(j.mode>=21&&j.mode<=25)ok=vpbig(j.mode-21);
 else if(j.mode==26)ok=hi10_chain();
 else if(j.mode==27)ok=vpbig_mode(0,true,6);
 else if(j.mode==28)ok=vpbig_mode(1,true,6);
 else if(j.mode==29)ok=vpbig_mode(5,false,6);
 else if(j.mode==30)ok=vpbig_mode(5,true,6);
 else if(j.mode==31)ok=vpbig_mode(6,false,6);
 else if(j.mode==32)ok=vpbig_mode(6,true,6);
 else if(j.mode==33)ok=vpbig_mode(0,false,4);
 else if(j.mode==34)ok=vpbig_mode(1,false,4);
 else if(j.mode>=35&&j.mode<=38)ok=vp_pp_probe((j.mode&1)==0,j.mode>=37,false);
 else if(j.mode==39)ok=vp_pp_delayed(false);
 else if(j.mode==40)ok=mono_probe();
 else if(j.mode>=41&&j.mode<=44)ok=pp_geometry(j.mode);
 else if(j.mode==45)ok=vp_pp_probe(false,true,true);
 else if(j.mode==46)ok=vp_pp_delayed(true);
 else if(j.mode>=47&&j.mode<=60)ok=h_matrix((j.mode-47)/2,(j.mode-47)%2);
 else if(j.mode>=61&&j.mode<=65)ok=limit_probe(j.mode-61);
 else if(j.mode==66||j.mode==67)ok=web_large(j.mode==67);
 else if(j.mode==68)ok=headers4k();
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
 status((Job){0},"ready");printf("MVD Remote Lab v0.14 limits / WebP\nSTART: exit\n");
 while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;run();gspWaitForVBlank();}
end:
 if(work)linearFree(work);if(stream)linearFree(stream);if(out)linearFree(out);gfxExit();return 0;
}
