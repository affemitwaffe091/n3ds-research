#include "../include/3ds.h"
#include "../include/3ds/services/mvd.h"
#include "../include/h264_access.h"
/* Isolate recovered MVD header from stock 3ds.h pulled by Citro3D.
 * Prototypes match installed c3d/base.h and c3d/renderqueue.h. */
#define C3D_DEFAULT_CMDBUF_SIZE 0x40000
extern bool C3D_Init(size_t);
extern void C3D_Fini(void);
extern void C3D_SyncTextureCopy(u32*,u32,u32*,u32,u32,u32);
extern void C3D_SyncMemoryFill(u32*,u32,u32*,u16,u32*,u32,u32*,u16);
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <malloc.h>
#define ROOT "sdmc:/3ds/memory-remote-lab/"
#define MAGIC 0x334d454d
#define MAX_CASES 128
#define MAX_SIZE (8u*1024*1024)
#define MAX_ROUNDS 65536
#define N 180
#define CAP (384u*1024)
#define RAW 3133440u
#define WS ((448u*8160+32)*6+0x2000+448u*8160+4096)
#define PP_BYTES (1024u*224*2)
#define OK MVD_STATUS_OK
extern void C3Di_RenderQueueWaitDone(void);
enum {READ32,WRITE32,COPY,CHASE,ARITH,FLUSH,INVAL,PLD_READ,LDM_COPY,GATHER,PPF,PSC,MVD_RAW,MVD_PP,READ8,READ16,READ64,CLEAR,RMW,PROC_FLUSH,PROC_INVAL,ALU_PACKED,PPF_GAP};
typedef struct {u32 mode,size,rounds,stride,pool,core,bgmode,bgsize,bgcore,bg2mode,bg2size,bg2core,delay_us,reserve,cpumode,bgpause_us;} Case;
typedef struct {u32 magic,id,n;} Job;
typedef struct {u32 mode,size,rounds,stride,pool,core,delay_us,pause_us;u8 *a,*b;u32 *perm;u32 ready,done,loops,err,actual,checksum;u64 ticks,units;bool continuous;Thread thread;} Worker;
typedef struct {Case c;u32 pass,err,actual,loops,checksum,frames,hash,bgloops,bg2loops,bgactual,bg2actual,clock_rc;u64 ticks,units,bgticks,bg2ticks,bgunits,bg2units,pop,wall;u64 au[N];u32 hashes[N];} Row;
static Row rows[MAX_CASES];
static Case cases[MAX_CASES];
static volatile u32 go,stop;
static u32 *fixture;static size_t fsize;
static const u8 *pack[N];static u32 plen[N];
static bool c3d,ptm;
static s32 pri=0x30;
static u32 oldreserve=0;
static double ms(u64 t){return t*1000.0/SYSCLOCK_ARM11;}
static void st(u32 *p,u32 x){__atomic_store_n(p,x,__ATOMIC_RELEASE);}
static u32 ld(u32 *p){return __atomic_load_n(p,__ATOMIC_ACQUIRE);}
static bool stopping(void){return __atomic_load_n(&stop,__ATOMIC_ACQUIRE)!=0;}
static void stopall(void){__atomic_store_n(&stop,1,__ATOMIC_RELEASE);}
static u32 rng(u32 *s){*s^=*s<<13;*s^=*s>>17;*s^=*s<<5;return *s;}
static void *alloc(u32 pool,u32 n){if(pool==0)return linearMemAlign(n,128);if(pool==1)return memalign(128,n);return vramMemAlignAt(n,128,pool==2?VRAM_ALLOC_A:VRAM_ALLOC_B);}
static void freemem(u32 pool,void *p){if(!p)return;if(pool==0)linearFree(p);else if(pool==1)free(p);else vramFree(p);}
static bool clean(void *p,u32 n){return R_SUCCEEDED(GSPGPU_FlushDataCache(p,n));}
static bool inv(void *p,u32 n){return R_SUCCEEDED(GSPGPU_InvalidateDataCache(p,n));}
static bool fillcheck(u8 *p,u32 n,u8 b){for(u32 i=0;i<n;i++)if(p[i]!=b)return false;return true;}
static void ldmcopy(u32 *d,const u32 *s,u32 bytes){
 u32 n=bytes/32;
 while(n--){asm volatile("ldmia %0!, {r4-r11}\n\tstmia %1!, {r4-r11}" : "+r"(s),"+r"(d)::"r4","r5","r6","r7","r8","r9","r10","r11","memory");}
}
static u32 tileoff(u32 x,u32 y){return (y/4)*1920*4+(x/8)*32+(y%4)*8+x%8;}
static void gather(u8 *d,const u8 *s,u32 fast){
 if(!fast){
 for(u32 y=0;y<272;y++)for(u32 x=0;x<480;x++)d[y*480+x]=s[tileoff(x*4+2,y*4+2)];
 for(u32 y=0;y<136;y++)for(u32 x=0;x<240;x++){u32 off=2088960+tileoff(x*8+4,y*4+2);d[130560+y*240+x]=s[off];d[163200+y*240+x]=s[off+1];}
 }else if(fast>=2){
 for(u32 y=0;y<272;y++){const u8 *p=s+y*7680+18;u16 *q=(u16*)(d+y*480);
  for(u32 x=0;x<240;x++,p+=32){
   if(fast==3&&x<236)asm volatile("pld [%0]"::"r"(p+128));
   q[x]=p[0]|((u16)p[4]<<8);
  }}
 for(u32 y=0;y<136;y++){const u8 *p=s+2088960+y*7680+20;u8 *u=d+130560+y*240,*v=d+163200+y*240;
  for(u32 x=0;x<240;x++,p+=32){
   if(fast==3&&x<236)asm volatile("pld [%0]"::"r"(p+128));
   u16 t=*(const u16*)p;u[x]=t;v[x]=t>>8;
  }}
 }else{
 for(u32 y=0;y<272;y++){const u8 *p=s+y*7680+18;u8 *q=d+y*480;
  for(u32 x=0;x<240;x++,p+=32){q[2*x]=p[0];q[2*x+1]=p[4];}}
 for(u32 y=0;y<136;y++){const u8 *p=s+2088960+y*7680+20;u8 *u=d+130560+y*240,*v=d+163200+y*240;
  for(u32 x=0;x<240;x++,p+=32){u[x]=p[0];v[x]=p[1];}}
 }
}
static bool isppf(u32 m){return m==PPF||m==PPF_GAP;}
static void ppfcopy(u8 *src,u8 *dst,u32 n,bool gap){
 C3D_SyncTextureCopy((u32*)(src+(gap?16:0)),GX_BUFFER_DIM(1,gap?1:0),(u32*)dst,GX_BUFFER_DIM(1,0),n,gap?12:8);
 C3Di_RenderQueueWaitDone();
}
static bool worker_init(Worker *w,u32 mode,u32 size,u32 rounds,u32 stride,u32 pool,u32 core,u32 delay,bool continuous){
 memset(w,0,sizeof *w);w->mode=mode;w->size=size;w->rounds=rounds;w->stride=stride;w->pool=pool;w->core=core;w->delay_us=delay;w->continuous=continuous;
 if(mode==GATHER){w->size=RAW;size=RAW;}
 if(mode==ARITH||mode==ALU_PACKED)return true;
 if(isppf(mode)){
  u32 sn=mode==PPF_GAP?size*2:size;
  w->a=alloc(0,sn+128);w->b=alloc(0,size+128);
  if(!w->a||!w->b)return false;
  for(u32 i=0;i<sn;i++)w->a[i]=(i*13u)^(i>>8);
  memset(w->a+sn,0xa5,128);memset(w->b,0xa5,size+128);
  return clean(w->a,sn+128)&&clean(w->b,size+128);
 }
 w->a=alloc(pool,size+128);if(!w->a)return false;
 memset(w->a,1,size);memset(w->a+size,0xa5,128);
 if(mode==COPY||mode==LDM_COPY||mode==GATHER){u32 n=mode==GATHER?195840:size;w->b=alloc(pool,n+128);if(!w->b)return false;memset(w->b,0,n);memset(w->b+n,0xa5,128);}
 if(mode==CHASE){u32 n=size/32;w->perm=malloc(n*4);if(!w->perm)return false;for(u32 i=0;i<n;i++)w->perm[i]=i;
 u32 s=1234567;for(u32 i=n-1;i;i--){u32 j=rng(&s)%(i+1),t=w->perm[i];w->perm[i]=w->perm[j];w->perm[j]=t;}
 for(u32 i=0;i<n;i++)*(u32*)(w->a+w->perm[i]*32)=w->perm[(i+1)%n];}
 if(mode==GATHER)for(u32 i=0;i<size;i++)w->a[i]=(i*13u)^(i>>8)^(i>>4);
 if(mode==INVAL||mode==PROC_INVAL){if(!clean(w->a,size))return false;}
 return true;
}
static void worker_free(Worker *w){freemem(w->pool,w->a);freemem(w->pool,w->b);free(w->perm);}
static bool validcpu(u32 m){return m<=GATHER||(m>=READ8&&m<=ALU_PACKED);}
static void worker(void *arg){
 Worker *w=arg;w->actual=svcGetProcessorID();st(&w->ready,1);
 while(!__atomic_load_n(&go,__ATOMIC_ACQUIRE)&&!stopping())svcSleepThread(10000);
 if(w->delay_us)svcSleepThread((s64)w->delay_us*1000);
 u32 sum=0,index=0;u64 units=0;u32 loops=0;u64 t=svcGetSystemTick();
 while(!stopping()&&(w->continuous||loops<w->rounds)){
  u32 n=w->size, stride=w->stride;u8 *a=w->a,*b=w->b;
  switch(w->mode){
  case READ32:case PLD_READ:{u32 s=0;for(u32 i=0;i<n;i+=stride){if(w->mode==PLD_READ&&i+128<n)asm volatile("pld [%0]"::"r"(a+i+128));s+=*(volatile u32*)(a+i);}sum+=s;units+=(u64)((n+stride-1)/stride)*4;break;}
  case READ8:for(u32 i=0;i<n;i+=stride)sum+=*(volatile u8*)(a+i);units+=(n+stride-1)/stride;break;
  case READ16:for(u32 i=0;i<n;i+=stride)sum+=*(volatile u16*)(a+i);units+=(u64)((n+stride-1)/stride)*2;break;
  case READ64:for(u32 i=0;i<n;i+=stride){u64 v=*(volatile u64*)(a+i);sum+=(u32)v+(u32)(v>>32);}units+=(u64)((n+stride-1)/stride)*8;break;
  case WRITE32:for(u32 i=0;i<n;i+=stride)*(volatile u32*)(a+i)=0x02020202;units+=(u64)((n+stride-1)/stride)*4;break;
  case COPY:memcpy(b,a,n);asm volatile(""::"r"(b):"memory");units+=n;break;
  case CLEAR:memset(a,2,n);asm volatile(""::"r"(a):"memory");units+=n;break;
  case LDM_COPY:ldmcopy((u32*)b,(u32*)a,n);units+=n;break;
  case RMW:for(u32 i=0;i<n;i+=stride)(*(volatile u32*)(a+i))++;units+=(u64)((n+stride-1)/stride)*8;break;
  case CHASE:for(u32 i=0;i<n/32;i++)index=*(volatile u32*)(a+index*32);units+=n/32;break;
  case ARITH:for(u32 i=0;i<n;i++){asm volatile("add %0,%0,#1\n\tadd %0,%0,#1\n\tadd %0,%0,#1\n\tadd %0,%0,#1\n\tadd %0,%0,#1\n\tadd %0,%0,#1\n\tadd %0,%0,#1\n\tadd %0,%0,#1":"+r"(sum));}units+=(u64)n*8;break;
  case ALU_PACKED:for(u32 i=0;i<n;i++){u32 v=0x01010101;asm volatile("uadd8 %0,%0,%1":"+r"(sum):"r"(v):"cc");}units+=(u64)n*4;break;
  case FLUSH:if(!clean(a,n))w->err=1;units+=n;break;
  case INVAL:if(!inv(a,n))w->err=1;units+=n;break;
  case PROC_FLUSH:if(R_FAILED(svcFlushProcessDataCache(CUR_PROCESS_HANDLE,(u32)a,n)))w->err=1;units+=n;break;
  case PROC_INVAL:if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)a,n)))w->err=1;units+=n;break;
  case GATHER:gather(b,a,stride<=3?stride:0);units+=195840;break;
  case PPF:case PPF_GAP:ppfcopy(a,b,n,w->mode==PPF_GAP);units+=n;break;
  default:w->err=2;break;
  }
  loops++;if(w->err)break;
  // Same-core background yields at chunk boundary; timed and reported.
  if(w->continuous&&w->pause_us)svcSleepThread((s64)w->pause_us*1000);
  else if(w->continuous&&w->core==0)svcSleepThread(0);
 }
 w->ticks=svcGetSystemTick()-t;w->units=units;w->loops=loops;
 u32 visits=(w->size+w->stride-1)/w->stride;
 if(w->mode==READ32||w->mode==PLD_READ){if(sum!=(u32)((u64)visits*loops*0x01010101u))w->err=3;}
 if(w->mode==READ8&&sum!=(u32)((u64)visits*loops))w->err=3;
 if(w->mode==READ16&&sum!=(u32)((u64)visits*loops*0x0101))w->err=3;
 if(w->mode==READ64&&sum!=(u32)((u64)visits*loops*0x02020202))w->err=3;
 if(w->mode==ARITH&&sum!=(u32)units)w->err=3;
 if(w->mode==ALU_PACKED&&sum!=(u32)((w->size*loops&255)*0x01010101u))w->err=3;
 if(w->mode==CHASE&&index!=0)w->err=3;
 if(w->mode==COPY||w->mode==LDM_COPY){if(loops&&memcmp(w->a,w->b,w->size))w->err=3;}
 if(w->mode==WRITE32||w->mode==RMW){u32 want=w->mode==WRITE32?(loops?0x02020202:0x01010101):0x01010101+loops;for(u32 i=0;i<w->size;i+=w->stride)if(*(u32*)(w->a+i)!=want){w->err=3;break;}}
 if(w->mode==CLEAR&&!fillcheck(w->a,w->size,loops?2:1))w->err=3;
 if(w->mode==GATHER&&loops){u8 *oracle=malloc(195840);if(!oracle)w->err=4;else{gather(oracle,w->a,false);if(memcmp(oracle,w->b,195840))w->err=3;free(oracle);}}
 if(isppf(w->mode)&&loops){
  if(!inv(w->b,w->size+128))w->err=1;
  else for(u32 i=0;i<w->size;i++){u32 off=w->mode==PPF_GAP?(i/16)*32+16+i%16:i;if(w->b[i]!=w->a[off]){w->err=3;break;}}
 }
 if(w->a&&!fillcheck(w->a+(w->mode==PPF_GAP?w->size*2:w->size),128,0xa5))w->err=5;
 if(w->b&&!fillcheck(w->b+(w->mode==GATHER?195840:w->size),128,0xa5))w->err=5;
 w->checksum=w->mode==CHASE?index:sum;st(&w->done,1);
}
static bool launch(Worker *w){w->thread=threadCreate(worker,w,0x8000,pri+1,w->core,false);return !!w->thread;}
static void join(Worker *w){if(w->thread){threadJoin(w->thread,U64_MAX);threadFree(w->thread);w->thread=NULL;}}
static bool awaitready(Worker *w){for(unsigned i=0;i<200;i++){if(ld(&w->ready))return true;svcSleepThread(1000000);}return false;}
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
static bool pop(Row *r,bool pp,u8 *work,u8 **outputs,u8 *seen,bool eos){
 for(unsigned k=0;k<20;k++){MVDSTD_H264Picture p;u64 t=svcGetSystemTick();Result rc=MVDSTD_H264NextPicture(eos,&p);r->pop+=svcGetSystemTick()-t;
 if(rc==OK)return true;
 if(rc!=MVD_STATUS_PICTURE_READY||p.picture_id>=N||seen[p.picture_id]||p.width!=1920||p.height!=1088||p.output_layout!=1||p.concealed_macroblocks||p.interlaced||p.field_picture){r->err=0x10000000u|(u32)rc;return false;}
 u8 *src=NULL;u32 len=0;
 if(pp){MVDSTD_OutputBuffersEntry e;if(MVDSTD_GetNextOutput(&e)!=OK)return false;
 for(unsigned i=0;i<10;i++)if(e.outdata0==osConvertOldLINEARMemToNew(outputs[i])||e.outdata0==(void*)outputs[i])src=outputs[i];
 len=PP_BYTES;
 }else{u32 base=osConvertVirtToPhys(work);if(p.output_bus_address<base||p.output_bus_address-base>WS-RAW)return false;src=work+p.output_bus_address-base;len=RAW;}
 if(!src)return false;
 // Sample two bounded 4KiB windows, identical for every arm; not full frame oracle.
 if(!inv(src,4096)||!inv(src+len-4096,4096))return false;
 r->hashes[p.picture_id]=samplehash(src,4096)^samplehash(src+len-4096,4096);
 seen[p.picture_id]=1;r->frames++;
 }return false;
}
static bool mvd(Row *r,bool pp){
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
 __atomic_store_n(&go,1,__ATOMIC_RELEASE);u64 start=svcGetSystemTick();
 for(unsigned id=0;id<N;id++){
 hidScanInput();if(hidKeysDown()&KEY_B){r->err=103;goto end;}
 u32 n=plen[id];memcpy(in,pack[id],n);memset(in+n,0,64);unsigned decoded=0;
 for(unsigned k=0;k<128;k++){
 if(!clean(in,n+64))goto end;
 MVDSTD_ProcessNALUnitOut o;u64 t=svcGetSystemTick();rc=MVDSTD_ProcessNALUnit((u32)osConvertOldLINEARMemToNew(in),osConvertVirtToPhys(in),n,id,0,&o);r->au[id]+=svcGetSystemTick()-t;
 if(rc==MVD_STATUS_HEADERS_READY){MVDSTD_H264Info inf;if(MVDSTD_H264GetInfo(&inf)!=OK||inf.width!=1920||inf.height!=1088||inf.interlaced_sequence)goto end;}
 else if(rc==MVD_STATUS_PICTURE_DECODED)decoded++;
 else if(rc!=MVD_STATUS_STREAM_PROCESSED&&rc!=OK){r->err=rc;goto end;}
 u32 left=o.remaining_size;if(left>n||(left==n&&rc!=MVD_STATUS_HEADERS_READY))goto end;
 if(left&&left<n){size_t off=annexb_mvd_resume(in,n,left);if(off==n){if(!annexb_mvd_zero_tail(in,n,left))goto end;left=0;}else{n-=off;memmove(in,in+off,n);memset(in+n,0,64);continue;}}
 if(left)continue;
 break;}
 if(decoded!=1)goto end;r->ticks+=r->au[id];
 if(!pop(r,pp,work,outputs,seen,false))goto end;
 }
 if(!pop(r,pp,work,outputs,seen,true))goto end;r->wall=svcGetSystemTick()-start;ok=r->frames==N;r->units=r->frames;
 end:stopall();
 if(link)MVDSTD_PpDisableCombinedMode();if(post)MVDSTD_PpRelease();if(dec)MVDSTD_H264Release();if(initialized)MVDSTD_Shutdown();if(opened)mvdstdClose();
 for(unsigned i=0;i<10;i++)if(outputs[i]){if(!inv(outputs[i]+PP_BYTES,4096)||!fillcheck(outputs[i]+PP_BYTES,4096,0xa5))ok=false;linearFree(outputs[i]);}
 if(work)linearFree(work);if(in)linearFree(in);
 for(unsigned i=0;i<N;i++)r->hash=(r->hash^r->hashes[i])*16777619u;
 if(!ok&&!r->err)r->err=104;return ok;
}
static bool gpu(Row *r){
 Case *c=&r->c;u32 n=c->size,srcn=c->mode==PPF_GAP?n*2:n;
 u8 *src=alloc(0,srcn+128),*dst=alloc(c->pool,n+128),*stage=NULL;bool pass=false;
 if(!src||!dst){r->err=201;goto end;}
 for(u32 i=0;i<srcn;i++)src[i]=(i*13u)^(i>>8);
 if(!clean(src,srcn))goto end;
 if(c->pool>=2){
  // VRAM allocation is GPU-addressable; never dereference it on CPU.
  if((uintptr_t)dst<0x1f000000u||(uintptr_t)dst+n+128>0x1f600000u){r->err=205;goto end;}
  stage=alloc(0,n+128);if(!stage){r->err=201;goto end;}
  memset(stage,0xa5,n+128);if(!clean(stage,n+128))goto end;
  ppfcopy(stage,dst,n+128,false);
 }else{memset(dst,0xa5,n+128);if(!clean(dst,n+128))goto end;}
 __atomic_store_n(&go,1,__ATOMIC_RELEASE);u64 t=svcGetSystemTick();
 for(unsigned k=0;k<c->rounds;k++){
  ppfcopy(src,dst,n,c->mode==PPF_GAP);r->loops++;
  hidScanInput();if(hidKeysDown()&KEY_B)break;
 }
 r->ticks=svcGetSystemTick()-t;stopall();r->units=(u64)n*r->loops;
 if(stage)ppfcopy(dst,stage,n+128,false);
 u8 *check=stage?stage:dst;
 if(!inv(check,n+128))goto end;
 r->checksum=*(u32*)check;pass=r->loops==c->rounds&&fillcheck(check+n,128,0xa5);if(!pass)r->err=204;
 for(u32 i=0;i<n&&pass;i++){u8 want=c->mode==PPF_GAP?src[(i/16)*32+16+i%16]:src[i];if(check[i]!=want){pass=false;r->err=202;}}
 end:stopall();freemem(0,src);freemem(c->pool,dst);freemem(0,stage);if(!pass&&!r->err)r->err=203;return pass;
}
static bool validate(Case c){
 if(c.mode>PPF_GAP||c.size<32||c.size>MAX_SIZE||c.size%32||!c.rounds||c.rounds>MAX_ROUNDS||!c.stride||c.stride>c.size||c.pool>3||c.core>3||c.reserve>50||(c.cpumode>3&&c.cpumode!=255)||c.delay_us>100000)return false;
 if(c.bgpause_us>100000||c.mode==PSC)return false; // failed oracle: disabled
 if(c.pool>=2&&c.size>1024*1024)return false;
 if((isppf(c.mode)?1:0)+(isppf(c.bgmode)?1:0)+(isppf(c.bg2mode)?1:0)>1)return false;
 if(c.mode==PPF||c.mode==PSC||c.mode==PPF_GAP){if(c.pool==1||c.rounds>512)return false;}
 else if(c.mode==MVD_RAW||c.mode==MVD_PP){if(c.pool||c.rounds!=1)return false;}
 else if(!validcpu(c.mode)||c.pool>=2)return false;
 if((c.mode==FLUSH||c.mode==INVAL)&&c.pool!=0)return false;
 u32 align=c.mode==READ8?1:c.mode==READ16?2:c.mode==READ64?8:4;
 if(c.mode!=GATHER&&c.stride%align)return false;
 if((u64)c.rounds*c.size>512ull*1024*1024)return false;
 if(c.bgmode!=255&&((!validcpu(c.bgmode)&&!isppf(c.bgmode))||c.bgsize<32||c.bgsize>MAX_SIZE||c.bgsize%32||c.bgcore>3))return false;
 if(c.bg2mode!=255&&((!validcpu(c.bg2mode)&&!isppf(c.bg2mode))||c.bg2size<32||c.bg2size>MAX_SIZE||c.bg2size%32||c.bg2core>3))return false;
 return true;
}
static void bench(Row *r,Case c){
 memset(r,0,sizeof *r);r->c=c;r->actual=svcGetProcessorID();if(!validate(c)){r->err=301;return;}
 Worker main={0},bg={0},bg2={0};bool pm=false,pb=false,pb2=false;
 __atomic_store_n(&go,0,__ATOMIC_RELEASE);__atomic_store_n(&stop,0,__ATOMIC_RELEASE);
 if(c.cpumode!=255){
  if(!ptm){r->err=306;goto end;}
  Result rc=PTMSYSM_ConfigureNew3DSCPU(c.cpumode);r->clock_rc=(u32)rc;
  if(R_FAILED(rc)){r->err=rc;goto end;}
  svcSleepThread(2000000);
 }
 if(c.reserve){Result rc=APT_SetAppCpuTimeLimit(c.reserve);if(R_FAILED(rc)){r->err=rc;goto end;}}
 if(c.bgmode!=255){pb=true;if(!worker_init(&bg,c.bgmode,c.bgsize,1,c.bgmode==READ64?8:c.bgmode==GATHER?2:4,0,c.bgcore,c.delay_us,true)){r->err=302;goto end;}
 bg.pause_us=c.bgpause_us;if(!launch(&bg)||!awaitready(&bg)){r->err=302;goto end;}}
 if(c.bg2mode!=255){pb2=true;if(!worker_init(&bg2,c.bg2mode,c.bg2size,1,c.bg2mode==READ64?8:c.bg2mode==GATHER?2:4,0,c.bg2core,0,true)||!launch(&bg2)||!awaitready(&bg2)){r->err=303;goto end;}}
 if(c.mode==MVD_RAW||c.mode==MVD_PP){r->pass=mvd(r,c.mode==MVD_PP);}
 else if(c.mode==PPF||c.mode==PSC||c.mode==PPF_GAP){r->pass=gpu(r);}
 else {pm=true;if(!worker_init(&main,c.mode,c.size,c.rounds,c.stride,c.pool,c.core,0,false)||!launch(&main)||!awaitready(&main)){r->err=304;goto end;}
 __atomic_store_n(&go,1,__ATOMIC_RELEASE);while(!ld(&main.done)){hidScanInput();if(hidKeysDown()&KEY_B){stopall();r->err=305;}svcSleepThread(1000000);}
 stopall();join(&main);r->pass=!main.err&&!r->err&&main.loops==c.rounds;r->err=r->err?r->err:main.err;r->actual=main.actual;r->loops=main.loops;r->checksum=main.checksum;r->ticks=main.ticks;r->units=main.units;}
 end:stopall();__atomic_store_n(&go,1,__ATOMIC_RELEASE);
 join(&main);join(&bg);join(&bg2);
 if(pb){r->bgloops=bg.loops;r->bgactual=bg.actual;r->bgticks=bg.ticks;r->bgunits=bg.units;if(bg.err){r->pass=0;r->err=bg.err;}}
 if(pb2){r->bg2loops=bg2.loops;r->bg2actual=bg2.actual;r->bg2ticks=bg2.ticks;r->bg2units=bg2.units;if(bg2.err){r->pass=0;r->err=bg2.err;}}
 if(pm)worker_free(&main);if(pb)worker_free(&bg);if(pb2)worker_free(&bg2);
 if(c.reserve)APT_SetAppCpuTimeLimit(oldreserve);
}
static void marker(u32 id,const char *s,u32 count){
 char p[128];snprintf(p,sizeof p,ROOT "%s-%lu.json",s,(unsigned long)id);FILE *f=fopen(p,"w");if(f){fprintf(f,"{\"id\":%lu,\"state\":\"%s\",\"count\":%lu}\n",(unsigned long)id,s,(unsigned long)count);fclose(f);}
}
static void exportrows(Job j,u32 count){
 char p[128];snprintf(p,sizeof p,ROOT "results-%lu.csv",(unsigned long)j.id);FILE *f=fopen(p,"w");if(!f)return;
 fprintf(f,"index,mode,size,rounds,stride,pool,core,bgmode,bgsize,bgcore,bg2mode,bg2size,bg2core,delay_us,reserve,cpumode,bgpause_us,clock_rc,pass,err,actual,loops,checksum,frames,hash,ticks,units,bgloops,bgactual,bgticks,bgunits,bg2loops,bg2actual,bg2ticks,bg2units,pop_ticks,wall_ticks\n");
 for(u32 i=0;i<count;i++){Row *r=&rows[i];Case *c=&r->c;
 fprintf(f,"%lu", (unsigned long)i);u32 *a=(u32*)c;for(unsigned k=0;k<sizeof *c/4;k++)fprintf(f,",%lu",(unsigned long)a[k]);
 fprintf(f,",%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%llu,%llu,%lu,%lu,%llu,%llu,%lu,%lu,%llu,%llu,%llu,%llu\n",(unsigned long)r->clock_rc,(unsigned long)r->pass,(unsigned long)r->err,(unsigned long)r->actual,(unsigned long)r->loops,(unsigned long)r->checksum,(unsigned long)r->frames,(unsigned long)r->hash,(unsigned long long)r->ticks,(unsigned long long)r->units,(unsigned long)r->bgloops,(unsigned long)r->bgactual,(unsigned long long)r->bgticks,(unsigned long long)r->bgunits,(unsigned long)r->bg2loops,(unsigned long)r->bg2actual,(unsigned long long)r->bg2ticks,(unsigned long long)r->bg2units,(unsigned long long)r->pop,(unsigned long long)r->wall);}
 fclose(f);snprintf(p,sizeof p,ROOT "au-%lu.csv",(unsigned long)j.id);f=fopen(p,"w");if(!f)return;fprintf(f,"index,au,ticks,hash\n");
 for(u32 i=0;i<count;i++)if(rows[i].c.mode==MVD_RAW||rows[i].c.mode==MVD_PP)for(unsigned k=0;k<N;k++)fprintf(f,"%lu,%u,%llu,%lu\n",(unsigned long)i,k,(unsigned long long)rows[i].au[k],(unsigned long)rows[i].hashes[k]);
 fclose(f);marker(j.id,"done",count);
}
static void run(void){
 FILE *f=fopen(ROOT "request.bin","rb");if(!f)return;Job j={0};
 bool ok=fread(&j,sizeof j,1,f)==1&&j.magic==MAGIC&&j.id&&j.n&&j.n<=MAX_CASES&&fread(cases,sizeof(Case),j.n,f)==j.n&&fgetc(f)==EOF;
 fclose(f);remove(ROOT "request.bin");if(!ok){marker(j.id,"rejected",0);return;}
 marker(j.id,"running",j.n);u32 count=0;
 for(;count<j.n;count++){hidScanInput();if(hidKeysDown()&KEY_B)break;bench(&rows[count],cases[count]);if(rows[count].err==305||rows[count].err==103){count++;break;}}
 if(ptm)PTMSYSM_ConfigureNew3DSCPU(3);exportrows(j,count);printf("Job %lu: %lu/%lu cases\n",(unsigned long)j.id,(unsigned long)count,(unsigned long)j.n);
}
int main(void){
 gfxInitDefault();consoleInit(GFX_BOTTOM,NULL);mkdir(ROOT,0777);remove(ROOT "request.bin");
 svcGetThreadPriority(&pri,CUR_THREAD_HANDLE);APT_GetAppCpuTimeLimit(&oldreserve);
 bool n3ds=false;APT_CheckNew3DS(&n3ds);if(!n3ds){printf("New 3DS required\n");goto end;}
 c3d=C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);if(!c3d){printf("GPU init failed\n");goto end;}
 ptm=R_SUCCEEDED(ptmSysmInit());marker(0,"ready",0);printf("Memory Remote Lab v0.3\n804MHz/L2 title request; typed PTM modes\nB: cancel, START: exit\n");
 while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;run();gspWaitForVBlank();}
 end:if(ptm){PTMSYSM_ConfigureNew3DSCPU(3);ptmSysmExit();}if(fixture)free(fixture);if(c3d)C3D_Fini();gfxExit();return 0;
}
