#include "../mvdinclude/3ds.h"
#include "../mvdinclude/3ds/services/mvd.h"
#include "../mvdinclude/h264_access.h"
#include "mvd_replay.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ROOT "sdmc:/3ds/memory-remote-lab/"
#define N MVD_PICTURES
#define CAP (384u*1024)
#define RAW 3133440u
#define WS ((448u*8160+32)*6+0x2000+448u*8160+4096)
#define PP_BYTES (1024u*224*2)
#define OK MVD_STATUS_OK
uint32_t mvd_ipc_active,mvd_current_au=UINT32_MAX;
bool mvd_probe_info;
u8 *video_input;u32 video_frontier,video_consumed,video_failed,video_next_size;
static u32 *fixture;static size_t fsize;
static const u8 *pack[N];static u32 plen[N];
static bool clean(void *p,u32 n){return R_SUCCEEDED(GSPGPU_FlushDataCache(p,n));}
static bool inv(void *p,u32 n){return R_SUCCEEDED(GSPGPU_InvalidateDataCache(p,n));}
static bool fillcheck(u8 *p,u32 n,u8 b){for(u32 i=0;i<n;i++)if(p[i]!=b)return false;return true;}
static bool loadfixture(void){
 if(fixture)return true;
 FILE *f=fopen(ROOT "r117-matched.bin","rb");if(!f)return false;
 fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
 if(n!=5919344){fclose(f);return false;}
 fixture=malloc(n);if(!fixture){fclose(f);return false;}
 bool ok=fread(fixture,1,n,f)==(size_t)n;fclose(f);fsize=n;
 u8 *p=(u8*)fixture;u32 cnt;memcpy(&cnt,p+4,4);
 if(!ok||memcmp(p,"R51A",4)||cnt!=N)goto fail;
 size_t off=8;for(unsigned i=0;i<N;i++){u32 l,typ;if(off+8>fsize)goto fail;memcpy(&l,p+off,4);memcpy(&typ,p+off+4,4);off+=8;if(!l||l>CAP||typ>2||off+l>fsize)goto fail;pack[i]=p+off;plen[i]=l;off+=l;}if(off==fsize)return true;
 fail:free(fixture);fixture=NULL;return false;
}
static u32 samplehash(const u8 *p,u32 n){u32 h=2166136261u;for(u32 i=0;i<n;i+=17)h=(h^p[i])*16777619;return h;}
static bool pop(MvdResult *r,bool pp,u8 *work,u8 **outputs,u8 *seen,bool eos){
 for(unsigned k=0;k<20;k++){MVDSTD_H264Picture p;u64 t=svcGetSystemTick();Result rc=MVDSTD_H264NextPicture(eos,&p);r->pop+=svcGetSystemTick()-t;
 if(rc==OK)return true;
 if(rc!=MVD_STATUS_PICTURE_READY||p.picture_id>=N||seen[p.picture_id]||p.width!=1920||p.height!=1088||p.output_layout!=1||p.concealed_macroblocks||p.interlaced||p.field_picture){r->err=0x10000000u|(u32)rc;return false;}
 u8 *src=NULL;u32 len=0;
 if(pp){MVDSTD_OutputBuffersEntry e;u64 q=svcGetSystemTick();Result rc2=MVDSTD_GetNextOutput(&e);r->output_ticks+=svcGetSystemTick()-q;if(rc2!=OK)return false;
 for(unsigned i=0;i<10;i++)if(e.outdata0==osConvertOldLINEARMemToNew(outputs[i])||e.outdata0==(void*)outputs[i])src=outputs[i];
 len=PP_BYTES;
 }else{u32 base=osConvertVirtToPhys(work);if(p.output_bus_address<base||p.output_bus_address-base>WS-RAW)return false;src=work+p.output_bus_address-base;len=RAW;}
 if(!src)return false;
 // Sample two bounded 4KiB windows, identical for every arm; not full frame oracle.
 u64 q=svcGetSystemTick();if(!inv(src,4096)||!inv(src+len-4096,4096))return false;
 r->hashes[p.picture_id]=samplehash(src,4096)^samplehash(src+len-4096,4096);
 r->readback_ticks+=svcGetSystemTick()-q;seen[p.picture_id]=1;r->out_tick[r->frames]=svcGetSystemTick();r->frames++;
 }return false;
}
bool mvd_replay(MvdResult *r,void (*begin)(void),void (*finish)(void)){
 bool pp=true;memset(r,0,sizeof *r);
 u8 *work=NULL,*in=NULL,*outputs[10]={0};bool opened=false,initialized=false,dec=false,post=false,link=false,ok=false;u8 seen[N]={0};
 if(!loadfixture()){r->err=101;return false;}
 work=linearAlloc(WS);in=linearAlloc(CAP+64);if(!work||!in){r->err=102;goto end;}
 memset(work,0,WS);if(!clean(work,WS))goto end;
 if(pp)for(unsigned i=0;i<10;i++){outputs[i]=linearAlloc(PP_BYTES+4096);if(!outputs[i])goto end;memset(outputs[i],0xa5,PP_BYTES+4096);if(!clean(outputs[i],PP_BYTES+4096))goto end;}
 Result rc=mvdstdOpen();if(R_FAILED(rc)){r->err=rc;goto end;}opened=true;
 rc=MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work),WS);if(rc!=0){r->err=rc;goto end;}initialized=true;
 rc=MVDSTD_H264Initialize(1,0,0,1);if(rc!=OK){r->err=rc;goto end;}dec=true;
 if(pp){rc=MVDSTD_PpInitialize();if(rc!=OK){r->err=rc;goto end;}post=true;
 rc=MVDSTD_PpEnableCombinedMode(1);if(rc!=OK){r->err=rc;goto end;}link=true;
 MVDSTD_Config c={0};c.input_type=MVD_INPUT_H264;c.inwidth=1920;c.inheight=1088;c.output_type=MVD_OUTPUT_BGR565;c.outwidth=800;c.outheight=224;c.physaddr_outdata0=osConvertVirtToPhys(outputs[0]);c.rgb_transform=1;c.coefficient_a=298;c.coefficient_b=409;c.coefficient_c=208;c.coefficient_d=100;c.coefficient_e=516;c.dithering_enable=1;c.framebuffer_enable=1;c.output_width_override=1024;c.output_height_override=224;
 rc=MVDSTD_SetConfig(&c);if(rc!=OK){r->err=rc;goto end;}
 MVDSTD_OutputBuffersEntryList l={0};l.total_entries=10;for(unsigned i=0;i<10;i++)l.entries[i].outdata0=osConvertOldLINEARMemToNew(outputs[i]);
 rc=mvdstdSetupOutputBuffers(&l,PP_BYTES);if(rc!=OK&&rc!=0){r->err=rc;goto end;}}
 u64 start=svcGetSystemTick();r->start=start;if(begin)begin();
 for(unsigned id=0;id<N;id++){
 __atomic_store_n(&mvd_current_au,id,__ATOMIC_RELEASE);
 hidScanInput();if(hidKeysDown()&KEY_B){r->err=103;goto end;}
 u32 n=plen[id];u32 off=pack[id]-(u8*)fixture;
 __atomic_store_n(&video_next_size,n,__ATOMIC_RELEASE);
 if(video_input){
  u64 w=svcGetSystemTick();bool waited=false;
  while(__atomic_load_n(&video_frontier,__ATOMIC_ACQUIRE)<off+n){
   waited=true;if(__atomic_load_n(&video_failed,__ATOMIC_ACQUIRE)||svcGetSystemTick()-w>15ull*SYSCLOCK_ARM11){r->err=105;goto end;}svcSleepThread(1000000);
  }
  if(waited){r->input_stalls++;r->input_wait+=svcGetSystemTick()-w;}
  r->frontier[id]=__atomic_load_n(&video_frontier,__ATOMIC_ACQUIRE);r->consumed[id]=off+n;
 }
 u64 q=svcGetSystemTick();memcpy(in,video_input?video_input+off:pack[id],n);
 if(video_input)__atomic_store_n(&video_consumed,off+n,__ATOMIC_RELEASE);memset(in+n,0,64);r->copy_ticks+=svcGetSystemTick()-q;unsigned decoded=0;
 for(unsigned k=0;k<128;k++){
 q=svcGetSystemTick();if(!clean(in,n+64))goto end;r->flush_ticks+=svcGetSystemTick()-q;
 MVDSTD_ProcessNALUnitOut o;__atomic_store_n(&mvd_ipc_active,1,__ATOMIC_RELEASE);u64 t=svcGetSystemTick();if(!r->au_begin[id])r->au_begin[id]=t;rc=MVDSTD_ProcessNALUnit((u32)osConvertOldLINEARMemToNew(in),osConvertVirtToPhys(in),n,id,0,&o);r->au_end[id]=svcGetSystemTick();r->au[id]+=r->au_end[id]-t;r->calls++;__atomic_store_n(&mvd_ipc_active,0,__ATOMIC_RELEASE);
 if(rc==MVD_STATUS_HEADERS_READY){MVDSTD_H264Info inf;if(MVDSTD_H264GetInfo(&inf)!=OK||inf.width!=1920||inf.height!=1088||inf.interlaced_sequence)goto end;}
 else if(rc==MVD_STATUS_PICTURE_DECODED)decoded++;
 else if(rc!=MVD_STATUS_STREAM_PROCESSED&&rc!=OK){r->err=rc;goto end;}
 u32 left=o.remaining_size;if(left>n||(left==n&&rc!=MVD_STATUS_HEADERS_READY))goto end;
 if(left&&left<n){size_t off=annexb_mvd_resume(in,n,left);if(off==n){if(!annexb_mvd_zero_tail(in,n,left))goto end;left=0;}else{n-=off;memmove(in,in+off,n);memset(in+n,0,64);continue;}}
 if(left)continue;
 break;}
 if(decoded!=1)goto end;r->ticks+=r->au[id];
 if(!pop(r,pp,work,outputs,seen,false))goto end;
 if(mvd_probe_info){MVDSTD_H264Info probe;q=svcGetSystemTick();Result ir=MVDSTD_H264GetInfo(&probe);r->info_ticks+=svcGetSystemTick()-q;r->info_calls++;if(ir!=OK||probe.width!=1920||probe.height!=1088)goto end;}
 }
 if(!pop(r,pp,work,outputs,seen,true))goto end;r->wall=svcGetSystemTick()-start;ok=r->frames==N;
 end:__atomic_store_n(&mvd_current_au,UINT32_MAX,__ATOMIC_RELEASE);__atomic_store_n(&mvd_ipc_active,0,__ATOMIC_RELEASE);r->end=svcGetSystemTick();if(finish)finish();
 if(link)MVDSTD_PpDisableCombinedMode();if(post)MVDSTD_PpRelease();if(dec)MVDSTD_H264Release();if(initialized)MVDSTD_Shutdown();if(opened)mvdstdClose();
 for(unsigned i=0;i<10;i++)if(outputs[i]){if(!inv(outputs[i]+PP_BYTES,4096)||!fillcheck(outputs[i]+PP_BYTES,4096,0xa5))ok=false;linearFree(outputs[i]);}
 if(work)linearFree(work);if(in)linearFree(in);
 for(unsigned i=0;i<N;i++)r->hash=(r->hash^r->hashes[i])*16777619u;
 if(!ok&&!r->err)r->err=104;return ok;
}

void mvd_replay_free(void){free(fixture);fixture=NULL;}
