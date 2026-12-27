
#include "owner.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
 uint32_t regs[56];unsigned claimed,starts,writes,allocated,freed,fail_fence,bad_read,fail_enable;
 uint64_t time;g1_buffer slots[3];
} Mock;
static int claim(void *v){Mock *m=v;if(m->claimed)return 0;m->claimed=1;return 1;}
static int rel(void *v){Mock *m=v;assert(m->claimed&&!m->regs[1]);m->claimed=0;return 1;}
static int init(void *v){Mock *m=v;m->regs[0]=0x67312398;return 1;}
static int rd(void *v,unsigned i,uint32_t *out){Mock *m=v;assert(m->claimed&&i<56);*out=m->regs[i];if(i==2&&m->bad_read)*out^=1;return 1;}
static int wr(void *v,unsigned i,uint32_t x){Mock *m=v;assert(m->claimed&&i>0&&i<56);m->writes++;m->regs[i]=x;
 if(i==1){assert(x==1);m->starts++;memset(m->slots[1].data,0x6d,G1_PIXELS);m->regs[1]=0x1100;if(m->fail_enable)return 0;}
 return 1;}
static int bar(void *v){return ((Mock*)v)->claimed;}
static int fence(void *v,int started){Mock *m=v;if(started&&m->fail_fence)return 0;m->regs[1]=0;return 1;}
static uint64_t now(void *v){return ((Mock*)v)->time;}
static void waitstep(void *v){((Mock*)v)->time+=100;}
static int alloc(void *v,size_t n,g1_buffer *b){Mock *m=v;unsigned j=0;while(j<3&&m->slots[j].data)j++;if(j==3)return 0;
 *b=(g1_buffer){calloc(1,n),n,j+1};if(!b->data)return 0;m->slots[j]=*b;m->allocated++;return 1;}
static int valid(void *v,const g1_buffer *b){Mock *m=v;return b->token&&b->token<=3&&m->slots[b->token-1].data==b->data&&m->slots[b->token-1].size==b->size;}
static int sync(void *v,g1_buffer *b,int dev){(void)dev;return valid(v,b);}
static int addr(void *v,const g1_buffer *b,uint32_t *a){if(!valid(v,b))return 0;*a=0x10000u*b->token;return 1;}
static void dispose(void *v,g1_buffer *b){Mock *m=v;assert(valid(v,b)&&!m->regs[1]);free(b->data);memset(&m->slots[b->token-1],0,sizeof *b);memset(b,0,sizeof *b);m->freed++;}
static const g1_owner_port port={claim,rel,init,rd,wr,bar,fence,now,waitstep};
static const g1_prepare_ops memory={alloc,valid,sync,addr,dispose};
int main(void){
 Mock m={0};g1_owner owner={0};g1_driver driver={0};unsigned char input[2450],out[G1_PIXELS];FILE *f=fopen("fixtures/v019-idr64.264","rb");assert(f&&fread(input,1,sizeof input,f)==sizeof input);fclose(f);
 assert(g1_owner_setup(&owner,&port,&m,&memory,&m));
 assert(g1_open(&driver,&g1_owner_backend,&owner)==G1_OK);
 assert(g1_decode_idr(&driver,input,sizeof input,out,sizeof out,1000)==G1_OK);
 assert(m.starts==1&&m.writes==51&&m.allocated==m.freed);
 for(unsigned i=0;i<sizeof out;i++)assert(out[i]==0x6d);
 puts("PASS fixed register sequence, readback, completion and owner fence");
 m.bad_read=1;assert(g1_decode_idr(&driver,input,sizeof input,out,sizeof out,1000)==G1_START);
 assert(m.starts==1&&m.allocated==m.freed);m.bad_read=0;
 puts("PASS readback mismatch prevents enable");
 m.fail_enable=1;m.fail_fence=1;
 assert(g1_decode_idr(&driver,input,sizeof input,out,sizeof out,1000)==G1_RECOVERY);
 assert(owner.started&&driver.state==G1_QUARANTINED&&m.allocated-m.freed==3);
 assert(g1_close(&driver)==G1_RECOVERY&&m.claimed);
 puts("PASS ambiguous enable failure retains ownership and all buffers");
 m.fail_enable=0;m.fail_fence=0;assert(g1_close(&driver)==G1_OK&&!m.claimed&&m.allocated==m.freed);
 assert(g1_open(&driver,&g1_owner_backend,&owner)==G1_OK);
 assert(g1_decode_idr(&driver,input,sizeof input,out,sizeof out,1000)==G1_OK);
 assert(g1_close(&driver)==G1_OK&&!m.claimed&&m.allocated==m.freed);
 puts("PASS explicit mock recovery and subsequent job");
 return 0;
}
