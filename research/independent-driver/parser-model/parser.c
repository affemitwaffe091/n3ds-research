#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "h264decapi.h"
#include "dwl.h"
#include <stdint.h>
#include "parser_events.h"
static u32 regs[128],next;
static int token,enabled,frames,pkt,active,bad,output_count;
static unsigned allocs,frees,live,peak,nm;
static ParserEvents ev;
static H264DecInst inst;
static unsigned char *stream;
static size_t streamcap;
struct alloc {u32 bus,size;void *p;} mem[128];
u32 DWLReadAsicID(void){return 0x67312398;}
void DWLReadAsicConfig(DWLHwConfig_t*c){memset(c,0,sizeof *c);c->maxDecPicWidth=1920;c->h264Support=3;c->tiledModeSupport=1;}
void DWLReadMCAsicConfig(DWLHwConfig_t*c){DWLReadAsicConfig(c);}
u32 DWLReadAsicCoreCount(void){return 1;}
const void*DWLInit(DWLInitParam_t*p){return &token;}
i32 DWLRelease(const void*p){return 0;}
i32 DWLReserveHw(const void*p,i32*c){*c=0;return 0;}
i32 DWLReserveHwPipe(const void*p,i32*c){return DWLReserveHw(p,c);}
void DWLReleaseHw(const void*p,i32 c){}
void*DWLmalloc(u32 n){return malloc(n);}
void*DWLcalloc(u32 n,u32 s){return calloc(n,s);}
void DWLfree(void*p){free(p);}
void*DWLmemcpy(void*d,const void*s,u32 n){return memcpy(d,s,n);}
void*DWLmemset(void*d,i32 c,u32 n){return memset(d,c,n);}
i32 DWLMallocLinear(const void*p,u32 n,DWLLinearMem_t*m){
 if(!n||nm>=128||n>0x0e000000u||next>0x30000000u-((n+4095u)&~4095u))return -1;
 m->virtualAddress=calloc(1,n);if(!m->virtualAddress)return -1;
 m->size=n;m->busAddress=next;next+=(n+4095u)&~4095u;
 mem[nm++]=(struct alloc){m->busAddress,n,m->virtualAddress};
 allocs++;live++;if(live>peak)peak=live;return 0;
}
i32 DWLMallocRefFrm(const void*p,u32 n,DWLLinearMem_t*m){return DWLMallocLinear(p,n,m);}
void DWLFreeLinear(const void*p,DWLLinearMem_t*m){
 if(!m->virtualAddress)return;
 for(unsigned i=0;i<nm;i++)if(mem[i].p==m->virtualAddress){
  free(m->virtualAddress);mem[i].p=NULL;m->virtualAddress=0;frees++;live--;return;
 }
 bad++;
}
void DWLFreeRefFrm(const void*p,DWLLinearMem_t*m){DWLFreeLinear(p,m);}
void DWLWriteReg(const void*p,i32 c,u32 a,u32 v){assert(a%4==0&&a/4<128);regs[a/4]=v;}
u32 DWLReadReg(const void*p,i32 c,u32 a){return regs[a/4];}
void DWLSetIRQCallback(const void*p,i32 c,DWLIRQCallbackFn*f,void*a){abort();}
void DWLEnableHW(const void*p,i32 c,u32 a,u32 v){
 DWLWriteReg(p,c,a,v);enabled=1;
 const unsigned char*aux=NULL;size_t n=0;
 for(unsigned i=0;i<nm;i++)if(mem[i].p&&regs[40]>=mem[i].bus&&regs[40]-mem[i].bus<mem[i].size){
  size_t off=regs[40]-mem[i].bus;aux=(unsigned char*)mem[i].p+off;n=mem[i].size-off;break;
 }
 ParserJob job={(unsigned)pkt,regs,60,aux,n};
 if(!aux||!n||!ev.job(ev.context,&job))bad++;
 frames++;
}
void DWLDisableHW(const void*p,i32 c,u32 a,u32 v){DWLWriteReg(p,c,a,v);}
i32 DWLWaitHwReady(const void*p,i32 c,u32 t){assert(enabled);enabled=0;regs[1]=0x1100;regs[12]+=regs[6]&0xffffff;return 0;}
static void output(const H264DecPicture*p){
 if(!ev.picture(ev.context,p->picId,p->picWidth,p->picHeight))bad++;
 output_count++;
}
int parser_begin(size_t packet_capacity,const ParserEvents *events){
 if(active||!events||!events->job||!events->picture||packet_capacity<64||packet_capacity>4u*1024u*1024u)return 0;
 memset(regs,0,sizeof regs);memset(mem,0,sizeof mem);
 frames=pkt=enabled=bad=output_count=0;allocs=frees=live=peak=nm=0;next=0x21100000;
 streamcap=packet_capacity+64;stream=calloc(1,streamcap);if(!stream)return 0;
 ev=*events;inst=0;
 if(H264DecInit(&inst,0,0,0,1)!=0){free(stream);stream=NULL;return 0;}
 active=1;return 1;
}
int parser_feed(const unsigned char*packet,size_t n,unsigned packet_id){
 if(!active||bad||!packet||!n||n>streamcap-64)return 0;
 pkt=(int)packet_id;memcpy(stream,packet,n);memset(stream+n,0,64);
 H264DecInput i={0};H264DecOutput o={0};i.pStream=stream;i.streamBusAddress=0x21000000;i.dataLen=n;i.picId=packet_id;
 for(unsigned k=0;k<32;k++){
  H264DecRet rc=H264DecDecode(inst,&i,&o);
  if(rc<0||o.dataLeft>i.dataLen){bad++;return 0;}
  H264DecPicture pic;while(H264DecNextPicture(inst,&pic,0)==H264DEC_PIC_RDY)output(&pic);
  if(bad)return 0;
  if(!o.dataLeft)return 1;
  if(o.pStrmCurrPos<stream||o.pStrmCurrPos>stream+n||o.dataLeft>(size_t)(stream+n-o.pStrmCurrPos)){bad++;return 0;}
  i.pStream=o.pStrmCurrPos;i.streamBusAddress=o.strmCurrBusAddress;i.dataLen=o.dataLeft;
 }
 bad++;return 0;
}
int parser_end(ParserStats *stats){
 if(!active||!stats)return 0;
 H264DecPicture pic;while(H264DecNextPicture(inst,&pic,1)==H264DEC_PIC_RDY)output(&pic);
 H264DecRelease(inst);free(stream);stream=NULL;active=0;
 if(live||allocs!=frees||enabled)bad++;
 *stats=(ParserStats){frames,output_count,bad,allocs,frees,peak};
 return !bad&&frames==output_count;
}
