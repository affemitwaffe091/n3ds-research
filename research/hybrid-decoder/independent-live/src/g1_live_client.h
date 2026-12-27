#pragma once
#include <3ds.h>
#include "g1_live_protocol.h"
typedef struct {Handle h;unsigned active,drained,submitted,returned;uint32_t last_serial;} g1l_client;
static inline void g1l_disconnect(g1l_client*c){if(c->h)svcCloseHandle(c->h);*c=(g1l_client){0};}
static inline int g1l_open(g1l_client*c){
 if(!c||c->h)return 0;
 srvSetBlockingPolicy(false);Result r=srvGetServiceHandle(&c->h,"g1:live");srvSetBlockingPolicy(true);
 if(R_FAILED(r)){c->h=0;return 0;}
 u32*q=getThreadCommandBuffer();q[0]=IPC_MakeHeader(G1L_OPEN,2,0);q[1]=G1L_VERSION;q[2]=G1L_REQUIRED;
 r=svcSendSyncRequest(c->h);
 if(R_FAILED(r)||q[0]!=IPC_MakeHeader(G1L_OPEN,4,0)||q[1]||q[2]!=G1L_MAGIC||q[3]!=G1L_VERSION||(q[4]&G1L_REQUIRED)!=G1L_REQUIRED){g1l_disconnect(c);return 0;}
 c->active=1;return 1;
}
static inline int g1l_submit(g1l_client*c,const void*au,unsigned n,uint32_t serial){
 if(!c->active||c->drained||!au||!n||n>G1L_INPUT_MAX||serial==UINT32_MAX||(c->submitted&&serial<=c->last_serial))return 0;
 u32*q=getThreadCommandBuffer();q[0]=IPC_MakeHeader(G1L_SUBMIT,2,2);q[1]=serial;q[2]=n;q[3]=IPC_Desc_Buffer(n,IPC_BUFFER_R);q[4]=(u32)au;
 Result r=svcSendSyncRequest(c->h);
 if(R_FAILED(r)||q[0]!=IPC_MakeHeader(G1L_SUBMIT,1,2)||q[1]||q[2]!=IPC_Desc_Buffer(n,IPC_BUFFER_R)||q[3]!=(u32)au)return 0;
 c->last_serial=serial;c->submitted++;return 1;
}
static inline int g1l_drain(g1l_client*c){
 if(!c->active||c->drained)return 0;
 u32*q=getThreadCommandBuffer();q[0]=IPC_MakeHeader(G1L_DRAIN,0,0);
 Result r=svcSendSyncRequest(c->h);
 if(R_FAILED(r)||q[0]!=IPC_MakeHeader(G1L_DRAIN,1,0)||q[1])return 0;
 c->drained=1;return 1;
}
/* Returns one picture, zero if no available picture, -1 for any error. */
static inline int g1l_pop(g1l_client*c,void*dst,unsigned n,g1l_picture*out){
 if(!c->active||!dst||!out||n!=G1L_FRAME_BYTES)return -1;
 u32*q=getThreadCommandBuffer();q[0]=IPC_MakeHeader(G1L_POP,1,2);q[1]=n;q[2]=IPC_Desc_Buffer(n,IPC_BUFFER_W);q[3]=(u32)dst;
 Result r=svcSendSyncRequest(c->h);
 if(R_FAILED(r)||q[0]!=IPC_MakeHeader(G1L_POP,8,2)||q[9]!=IPC_Desc_Buffer(n,IPC_BUFFER_W)||q[10]!=(u32)dst)return -1;
 if(q[1]==G1L_EMPTY)return 0;
 if(q[1]!=G1L_OK||c->returned>=c->submitted)return -1;
 *out=(g1l_picture){q[2],q[3],q[4],q[5],q[6],q[7],q[8]};
 if(out->serial>c->last_serial||!g1l_picture_valid(out))return -1;
 c->returned++;return 1;
}
static inline int g1l_close(g1l_client*c){
 if(!c->active){g1l_disconnect(c);return 1;}
 u32*q=getThreadCommandBuffer();q[0]=IPC_MakeHeader(G1L_CLOSE,0,0);
 Result r=svcSendSyncRequest(c->h);int ok=R_SUCCEEDED(r)&&q[0]==IPC_MakeHeader(G1L_CLOSE,1,0)&&!q[1];
 g1l_disconnect(c);return ok;
}
