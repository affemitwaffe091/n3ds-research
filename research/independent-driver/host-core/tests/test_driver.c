
#include "g1_driver.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { DENY=1, INIT_FAIL=2, ALLOC_FAIL=4, VALID_FAIL=8, SYNC_IN_FAIL=16,
 START_FAIL=32, NEVER=64, HW_FAIL=128, STALE=256, QUIESCE_FAIL=512,
 SYNC_OUT_FAIL=1024, RELEASE_FAIL=2048, CORRUPT=4096, CLOCK_STUCK=8192,
 CLOCK_BACK=16384, AUX_ALLOC_FAIL=32768, AUX_SYNC_FAIL=65536 };
typedef struct {
 unsigned flags,claims,releases,allocs,frees,starts,polls,quiesces,waits;
 int held,active;uint64_t time;uint32_t seq;
 g1_buffer *destination;const uint8_t *oracle;
} mock;
static int claim(void *v){mock*m=v;if(m->flags&DENY||m->held)return 0;m->held=1;m->claims++;return 1;}
static int init(void *v){mock*m=v;assert(m->held);return !(m->flags&INIT_FAIL);}
static int alloc(void *v,size_t n,g1_buffer*b){
 mock*m=v;assert(m->held&&!m->active);
 if((m->flags&ALLOC_FAIL)&&m->allocs%2==1)return 0;
 if((m->flags&AUX_ALLOC_FAIL)&&n==G1_AUX_BYTES)return 0;
 b->data=malloc(n);if(!b->data)return 0;b->size=n;b->token=++m->allocs;return 1;
}
static int valid(void*v,const g1_buffer*b){mock*m=v;return !(m->flags&VALID_FAIL)&&b->data&&b->size&&b->token;}
static int syncbuf(void*v,g1_buffer*b,int dev){mock*m=v;assert(b->data&&m->held);if(dev&&b->size==G1_AUX_BYTES&&(m->flags&AUX_SYNC_FAIL))return 0;return !(m->flags&(dev?SYNC_IN_FAIL:SYNC_OUT_FAIL));}
static int address(void*v,const g1_buffer*b,uint32_t*a){(void)v;*a=0x10000u+(uint32_t)(b->token%3u)*0x10000u;return 1;}
static int submit(void*v,const g1_idr*i,const g1_config*prepared,const g1_buffer*b,size_t n,g1_buffer*out,const g1_buffer*aux,uint32_t seq){
 mock*m=v;assert(m->held&&!m->active&&i->width==64&&i->height==64&&i->slice_qp==17&&i->pps_initial_qp==20&&n+64<=b->size);
 for(size_t j=n;j<n+64;j++)assert(((uint8_t*)b->data)[j]==0);
 assert(out->size==G1_DST_BYTES&&aux->size==G1_AUX_BYTES);
 g1_config c;uint32_t ib,ob,ab;assert(address(v,b,&ib)&&address(v,out,&ob)&&address(v,aux,&ab));
 int observed=n==i->slice_length+3;
 assert(n==i->slice_length+(observed?3u:4u));
 assert((observed?g1_generate_observed_config:g1_generate_config)(i,n,(g1_dma_region){ib,b->size},(g1_dma_region){ob,out->size},(g1_dma_region){ab,aux->size},&c)==G1_OK);
 assert(!memcmp(b->data,observed?"\0\0\1":"\0\0\0\1",observed?3:4));
 assert(c.reg[6]>>25==84&&!(c.valid&2));
 assert(prepared->valid==c.valid&&!memcmp(prepared->reg,c.reg,sizeof c.reg));m->starts++;m->polls=0;m->active=1;m->seq=seq;m->destination=out;
 return !(m->flags&START_FAIL);
}
static g1_status status(void*v,uint32_t*seq){
 mock*m=v;assert(m->active);m->polls++;*seq=m->seq;
 if(m->flags&HW_FAIL)return G1_ERROR;
 if(m->flags&NEVER||m->polls<4)return G1_BUSY;
 if(m->flags&STALE){*seq=m->seq-1;return G1_DONE;}
 /* Oracle injection simulates completion, NOT H.264 decoding. */
 memcpy(m->destination->data,m->oracle,6144);
 if(m->flags&CORRUPT)((uint8_t*)m->destination->data)[0]^=1;
 return G1_DONE;
}
static uint64_t now(void*v){return ((mock*)v)->time;}
static void waitstep(void*v){mock*m=v;m->waits++;if(m->flags&CLOCK_BACK)m->time--;else if(!(m->flags&CLOCK_STUCK))m->time+=50;}
static int quiet(void*v){mock*m=v;m->quiesces++;if(m->flags&QUIESCE_FAIL)return 0;m->active=0;return 1;}
static void dispose(void*v,g1_buffer*b){mock*m=v;assert(!m->active&&m->held);free(b->data);memset(b,0,sizeof *b);m->frees++;}
static int release(void*v){mock*m=v;assert(m->held&&!m->active);if(m->flags&RELEASE_FAIL)return 0;m->held=0;m->releases++;return 1;}
static const g1_backend ops={claim,init,alloc,valid,syncbuf,address,submit,status,now,waitstep,quiet,dispose,release};
static unsigned cases;
static void check(const char *n,int good){if(!good){fprintf(stderr,"FAIL %s\n",n);exit(1);}printf("PASS %s\n",n);cases++;}
static uint8_t *load(const char *p,size_t*n){FILE*f=fopen(p,"rb");assert(f);assert(!fseek(f,0,SEEK_END));long z=ftell(f);assert(z>0);rewind(f);*n=(size_t)z;uint8_t*b=malloc(*n);assert(b&&fread(b,1,*n,f)==*n);fclose(f);return b;}
int main(void){
 size_t n,nr;uint8_t *f=load("fixtures/v019-idr64.264",&n),*ref=load("fixtures/v019-idr64.nv12",&nr);assert(nr==6144);
 g1_idr i;
 check("parse fixture",g1_parse_idr(f,n,&i)==G1_OK);
 printf("IDR profile=%u level=%u size=%ux%u refs=%u cabac=%u qp=%d transform8x8=%u frame_num=%u idr_id=%u rbsp_header_bits=%zu slice_bytes=%zu\n",i.profile,i.level,i.width,i.height,i.refs,i.cabac,i.slice_qp,i.transform8x8,i.frame_num,i.idr_id,i.header_rbsp_bits,i.slice_length);
 check("SPS/PPS/slice values",i.width==64&&i.height==64&&i.profile==100&&i.refs==1&&i.cabac==1&&i.slice_qp==17&&i.pps_initial_qp==20&&i.qp_delta==-3&&i.transform8x8==1&&i.frame_num==0&&i.idr_id==0&&i.header_rbsp_bits==24);
 check("truncated headers rejected",g1_parse_idr(f,16,&i)!=G1_OK);
 uint8_t *copy=malloc(n*2);assert(copy);memcpy(copy,f,n);memcpy(copy+n,f,n);
 check("multiple IDRs rejected",g1_parse_idr(copy,n*2,&i)!=G1_OK);
 memcpy(copy,f,n);copy[4]|=128;check("forbidden bit rejected",g1_parse_idr(copy,n,&i)!=G1_OK);
 for(unsigned k=0;k<2000;k++){
  uint32_t x=k+1;for(unsigned j=0;j<64;j++){x=x*1664525u+1013904223u;copy[j]=x>>24;}
  copy[0]=copy[1]=0;copy[2]=1;(void)g1_parse_idr(copy,64,&i);
 }
 check("2000 malformed input smoke cases",1);
 struct {unsigned flag;g1_result want;const char *name;} t[]={
 {0,G1_OK,"normal completion"},{ALLOC_FAIL,G1_MEMORY,"partial allocation failure"},
 {AUX_ALLOC_FAIL,G1_MEMORY,"aux allocation failure"},{AUX_SYNC_FAIL,G1_SYNC,"aux cache failure"},{VALID_FAIL,G1_MEMORY,"invalid buffer"},{SYNC_IN_FAIL,G1_SYNC,"input cache failure"},
 {START_FAIL,G1_START,"partial submission failure"},{NEVER,G1_TIMEOUT,"deadline"},
 {HW_FAIL,G1_HW,"hardware error"},{STALE,G1_STALE,"stale completion"},
 {SYNC_OUT_FAIL,G1_SYNC,"output cache failure"},{NEVER|CLOCK_STUCK,G1_TIMEOUT,"poll budget with frozen clock"},
 {NEVER|CLOCK_BACK,G1_TIMEOUT,"nonmonotonic clock"},{CORRUPT,G1_OK,"oracle mismatch detectable"}};
 uint8_t output[6144];
 for(unsigned k=0;k<sizeof(t)/sizeof(*t);k++){
  mock m={.flags=t[k].flag,.time=100,.oracle=ref};g1_driver d={0};memset(output,0xa5,sizeof output);
  assert(g1_open(&d,&ops,&m)==G1_OK);
  g1_result r=g1_decode_idr(&d,f,n,output,sizeof output,1000);
  check(t[k].name,r==t[k].want&&d.state==G1_OWNED&&!m.active&&m.allocs==m.frees);
  if(r==G1_OK){check("mock output comparison",!!memcmp(output,ref,nr)==!!(m.flags&CORRUPT));}
  else {for(size_t j=0;j<nr;j++)assert(output[j]==0xa5);}
  assert(g1_close(&d)==G1_OK&&!m.held&&m.releases==1);
 }
 mock m={.flags=DENY,.oracle=ref};g1_driver d={0};
 check("denied ownership",g1_open(&d,&ops,&m)==G1_OWNERSHIP&&!m.held&&!m.starts);
 m.flags=INIT_FAIL;check("failed initialization rolls back",g1_open(&d,&ops,&m)==G1_START&&!m.held&&d.state==G1_CLOSED);
 m.flags=NEVER|QUIESCE_FAIL;assert(g1_open(&d,&ops,&m)==G1_OK);
 check("failed abort quarantines",g1_decode_idr(&d,f,n,output,sizeof output,1000)==G1_RECOVERY&&d.state==G1_QUARANTINED&&m.active&&m.held&&m.allocs==3&&m.frees==0&&d.aux.data);
 check("no submission in quarantine",g1_decode_idr(&d,f,n,output,sizeof output,1000)==G1_STATE&&m.starts==1);
 check("no free or release on failed close",g1_close(&d)==G1_RECOVERY&&m.frees==0&&m.held);
 m.flags=0;check("verified recovery permits close",g1_close(&d)==G1_OK&&!m.held&&m.frees==m.allocs);
 m.flags=RELEASE_FAIL;assert(g1_open(&d,&ops,&m)==G1_OK);
 check("release failure retains ownership",g1_close(&d)==G1_RECOVERY&&m.held&&d.state==G1_QUARANTINED);
 m.flags=0;assert(g1_close(&d)==G1_OK);
 assert(g1_open(&d,&ops,&m)==G1_OK);
 check("output capacity gate",g1_decode_idr(&d,f,n,output,6143,1000)==G1_INVALID&&d.state==G1_OWNED);
 check("repeated submission 1",g1_decode_idr(&d,f,n,output,sizeof output,1000)==G1_OK&&!memcmp(output,ref,nr));
 check("repeated submission 2",g1_decode_idr(&d,f,n,output,sizeof output,1000)==G1_OK&&!memcmp(output,ref,nr));
 assert(g1_close(&d)==G1_OK&&m.allocs==m.frees);
 assert(g1_open_profile(&d,&ops,&m,G1_PROFILE_LINUX)==G1_OK);
 check("selectable Linux lifecycle",g1_decode_idr(&d,f,n,output,sizeof output,1000)==G1_OK&&!memcmp(output,ref,nr));
 assert(g1_close(&d)==G1_OK);
 free(copy);free(f);free(ref);
 printf("%u assertions passed; backend injects oracle, no physical decoding.\n",cases);return 0;
}
