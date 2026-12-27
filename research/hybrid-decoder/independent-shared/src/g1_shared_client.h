#pragma once
#include <3ds.h>
#include "g1_shared_protocol.h"
typedef struct {
 Handle service;Thread worker;u8*arena;u32 bytes,map_bytes,seq,pp_stride;
 unsigned pp_active,pp_registered,pp_next,pp_selected,pp_spare;
 u8 *out[GS_PP_COUNT];unsigned pp_map[10];
 volatile gs_mailbox*mb;
 unsigned worker_done,closed;
 Result worker_rc;u32 worker_header,worker_result;
} gs_client;
static inline int gs_flush(const volatile void*p,size_t n){return R_SUCCEEDED(svcFlushProcessDataCache(CUR_PROCESS_HANDLE,(u32)(uintptr_t)p,n));}
static inline int gs_inval(const volatile void*p,size_t n){return R_SUCCEEDED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)(uintptr_t)p,n));}
static void gs_map_worker(void*v){
 gs_client*s=v;u32*q=getThreadCommandBuffer();
 q[0]=IPC_MakeHeader(GS_MAP,4,2);q[1]=GS_VERSION;q[2]=s->map_bytes;q[3]=s->bytes;q[4]=s->pp_stride;
 q[5]=IPC_Desc_Buffer(s->map_bytes,IPC_BUFFER_RW);q[6]=(u32)s->arena;
 s->worker_rc=svcSendSyncRequest(s->service);s->worker_header=q[0];s->worker_result=q[1];
 __atomic_store_n(&s->worker_done,1,__ATOMIC_RELEASE);
}
static int gs_call(gs_client*s,unsigned cmd,unsigned serial,unsigned bytes,unsigned end,gs_reply*r){
 if(!s->worker||s->closed||s->seq==UINT32_MAX||__atomic_load_n(&s->worker_done,__ATOMIC_ACQUIRE))return 0;
 gs_request q={.seq=++s->seq,.cmd=cmd,.serial=serial,.bytes=bytes,.end=end};
 memcpy((void*)&s->mb->req,&q,sizeof q);__dsb();
 if(!gs_flush(&s->mb->req,sizeof q))return 0;
 u64 start=svcGetSystemTick();
 for(;;){
  if(!gs_inval(&s->mb->rep,sizeof *r))return 0;
  __dsb();memcpy(r,(const void*)&s->mb->rep,sizeof *r);
  if(r->seq==q.seq)return 1;
  if(r->seq>q.seq||svcGetSystemTick()-start>10ull*SYSCLOCK_ARM11)return 0;
  if(__atomic_load_n(&s->worker_done,__ATOMIC_ACQUIRE)){
   if(!gs_inval(&s->mb->rep,sizeof *r))return 0;
   __dsb();memcpy(r,(const void*)&s->mb->rep,sizeof *r);
   return r->seq==q.seq;
  }
  svcSleepThread(50000);
 }
}
static int gs_connect(gs_client*s,u8*arena,u32 bytes,u32 stride){
 if(!s||!arena||(bytes&4095)||((uintptr_t)arena&4095)||bytes>UINT32_MAX-GS_PAGE||stride>UINT32_MAX/GS_PP_COUNT||stride*GS_PP_COUNT>UINT32_MAX-GS_PAGE-bytes)return 0;
 u32 all=bytes+stride*GS_PP_COUNT;
 *s=(gs_client){.arena=arena,.bytes=bytes,.pp_stride=stride,.map_bytes=all+GS_PAGE,
  .mb=(volatile gs_mailbox*)(arena+all),.pp_spare=10,.pp_selected=UINT32_MAX};
 if(stride)for(unsigned i=0;i<GS_PP_COUNT;i++)s->out[i]=arena+bytes+i*stride;
 memset((void*)s->mb,0,GS_PAGE);
 if(!gs_flush(s->mb,GS_PAGE))return 0;
 srvSetBlockingPolicy(false);Result rc=srvGetServiceHandle(&s->service,"g1:live");srvSetBlockingPolicy(true);
 if(R_FAILED(rc)){s->service=0;return 0;}
 s->worker=threadCreate(gs_map_worker,s,16*1024,0x31,-1,false);
 if(!s->worker){svcCloseHandle(s->service);s->service=0;return 0;}
 return 1;
}
static int gs_finish(gs_client*s){
 if(!s->worker)return 1;
 if(!s->closed){
  gs_reply r;
  if(!gs_call(s,GS_CLOSE,0,0,0,&r)||r.result!=GS_OK||r.state!=GS_CLOSED)return 0;
  s->closed=1;
 }
 if(R_FAILED(threadJoin(s->worker,5000000000ull)))return 0;
 if(R_FAILED(s->worker_rc)||s->worker_header!=IPC_MakeHeader(GS_MAP,1,2)||s->worker_result)return 0;
 threadFree(s->worker);s->worker=NULL;svcCloseHandle(s->service);s->service=0;return 1;
}
/* Nintendo-compatible subset consumed by the existing native hybrid path.
 * Only translates driver requests and responses; scheduler and picture
 * consumption remain the original implementation. */
static Result gs_request_mvd(gs_client*s,u32*q,const u8*input){
 u32 h=q[0],a=q[1],b=q[2],d=q[3],e=q[4];gs_reply r={0};
 memset(q,0,40*sizeof *q);
 q[0]=(h&0xffff0000u)|(17u<<6);
 q[1]=0xD900182Fu;
 if(h==0x10082){
  if(gs_call(s,GS_INIT,GS_MAGIC,GS_VERSION,0,&r)&&r.result==GS_OK)q[1]=0;
 }else if(h==0x50100){if(e==1)q[1]=0x17000u;}
 else if(h==0x80142){
  if(!input||!d||d>GS_INPUT)return 0;
  memcpy(s->arena,input,d);memset(s->arena+d,0,64);
  if(gs_flush(s->arena,d+64)&&gs_call(s,GS_FEED,e,d,0,&r)&&r.result==GS_OK){q[1]=0x17003u;q[4]=0;}
 }else if(h==0x90042||h==0x000b0000){
  if(!gs_call(s,h==0x90042?GS_POP:GS_PEEK,0,0,h==0x90042?a:0,&r))return 0;
  if(r.result==GS_EMPTY){q[1]=0x17000u;return 0;}
  if(r.result!=GS_OK||r.width!=1920||r.height!=1088||r.layout!=1||r.damage||
     r.offset>s->bytes||GS_FRAME>s->bytes-r.offset||(r.offset&7))return 0;
  u8*p=s->arena+r.offset;
  q[1]=0x17002u;q[2]=r.width;q[3]=r.height;
  q[8]=(u32)osConvertOldLINEARMemToNew(p);q[9]=osConvertVirtToPhys(p);q[10]=r.serial;q[11]=r.idr;q[17]=1;
 }else if(h==0x180000){
  if(s->pp_stride&&gs_call(s,GS_PP_ENABLE,0,0,0,&r)&&r.result==GS_OK){s->pp_active=1;q[1]=0x17000u;}
 }else if(h==0x1b0040||h==0x1e0044){if(s->pp_active)q[1]=0x17000u;}
 else if(h==0x200002){
  if(!s->pp_registered||s->pp_selected!=UINT32_MAX)return 0;
  unsigned index=s->pp_map[s->pp_next%10];
  if(gs_call(s,GS_PP_SELECT,index,0,0,&r)&&r.result==GS_OK){
   s->pp_selected=s->pp_next%10;q[1]=0x17000u;q[2]=(u32)osConvertOldLINEARMemToNew(s->out[index]);q[3]=0;
  }
 }else if(h==0x00210100){
  if(s->pp_selected>=10||b||a!=(u32)osConvertOldLINEARMemToNew(s->out[s->pp_map[s->pp_selected]])||
     d!=(u32)osConvertOldLINEARMemToNew(s->out[s->pp_spare]))return 0;
  unsigned old=s->pp_map[s->pp_selected];s->pp_map[s->pp_selected]=s->pp_spare;s->pp_spare=old;
  s->pp_next++;s->pp_selected=UINT32_MAX;q[1]=0x17000u;
 }else if(h==0x1c0000){q[1]=0;}
 else if(h==0x190000){
  if(gs_call(s,GS_PP_DISABLE,0,0,0,&r)&&r.result==GS_OK){s->pp_active=0;q[1]=0;}
 }else if(h==0x70000){q[1]=0;}
 else if(h==0x20000){q[1]=gs_finish(s)?0:0xD900182Fu;}
 (void)b;return 0;
}

static int gs_register_outputs(gs_client*s,u8*const*out,unsigned bytes){
 if(!s->pp_active||!s->pp_stride||bytes!=1024u*224*2||s->pp_registered)return 0;
 for(unsigned i=0;i<GS_PP_COUNT;i++)if(out[i]!=s->out[i])return 0;
 for(unsigned i=0;i<10;i++)s->pp_map[i]=i;
 s->pp_registered=1;return 1;
}
