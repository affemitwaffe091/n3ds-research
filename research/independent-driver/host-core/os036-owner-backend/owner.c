
#include "owner.h"
#include <string.h>
#define G1_ID 0x67312398u
#define EXPECTED_MASK (((1ULL<<50)-4)|(1ULL<<51)|(1ULL<<55))
static int rd(g1_owner *o,unsigned n,uint32_t *v){return o->held&&o->port->read_word(o->port_ctx,n,v);}
static int wr(g1_owner *o,unsigned n,uint32_t v){return o->held&&o->port->write_word(o->port_ctx,n,v);}
static int barrier(g1_owner *o){return o->port->barrier(o->port_ctx);}
static int idle(g1_owner *o){uint32_t id=0,s=1;return rd(o,0,&id)&&id==G1_ID&&rd(o,1,&s)&&s==0;}
int g1_owner_setup(g1_owner *o,const g1_owner_port *p,void *pc,const g1_prepare_ops *m,void *mc){
 if(!o||o->held||!p||!p->claim||!p->release||!p->initialize||!p->read_word||!p->write_word||
 !p->barrier||!p->fence||!p->now_us||!p->wait_step||!m||!m->allocate||!m->validate||!m->sync||
 !m->address||!m->free_buffer)return 0;
 *o=(g1_owner){.port=p,.port_ctx=pc,.memory=m,.memory_ctx=mc};return 1;
}
static int claim(void *v){g1_owner *o=v;if(!o->port||o->held||!o->port->claim(o->port_ctx))return 0;o->held=1;return 1;}
static int initialize(void *v){g1_owner *o=v;return o->held&&o->port->initialize(o->port_ctx)&&barrier(o)&&idle(o);}
static int alloc(void *v,size_t n,g1_buffer *b){g1_owner *o=v;return o->held&&!o->started&&o->memory->allocate(o->memory_ctx,n,b);}
static int valid(void *v,const g1_buffer *b){g1_owner *o=v;return o->held&&o->memory->validate(o->memory_ctx,b);}
static int syncbuf(void *v,g1_buffer *b,int for_device){g1_owner *o=v;return valid(o,b)&&o->memory->sync(o->memory_ctx,b,for_device);}
static int address(void *v,const g1_buffer *b,uint32_t *a){g1_owner *o=v;return valid(o,b)&&o->memory->address(o->memory_ctx,b,a);}
static int submit(void *v,const g1_idr *i,const g1_config *c,const g1_buffer *in,size_t n,g1_buffer *out,const g1_buffer *aux,uint32_t seq){
 g1_owner *o=v;uint32_t a,b,t,x;
 if(!o->held||o->started||!seq||!i||!c||i->width!=64||i->height!=64||n!=1858||
 c->valid!=EXPECTED_MASK||!address(o,in,&a)||!address(o,out,&b)||!address(o,aux,&t))return 0;
 /* Re-derive the full config from the owned buffers; never trust a wire
  * client to provide register values or addresses. */
 g1_config expected;
 if(g1_generate_observed_config(i,n,(g1_dma_region){a,in->size},(g1_dma_region){b,out->size},
 (g1_dma_region){t,aux->size},&expected)!=G1_OK||expected.valid!=c->valid)return 0;
 for(unsigned j=0;j<56;j++)if((c->valid&(1ULL<<j))&&expected.reg[j]!=c->reg[j])return 0;
 if(!idle(o))return 0;
 /* Match the physically proven one-shot configuration order. */
 for(unsigned j=3;j<=49;j++)if(!wr(o,j,c->reg[j]))return 0;
 if(!wr(o,51,c->reg[51])||!wr(o,55,c->reg[55])||!wr(o,2,c->reg[2])||!barrier(o))return 0;
 for(unsigned j=2;j<56;j++)if(c->valid&(1ULL<<j))if(!rd(o,j,&x)||x!=c->reg[j])return 0;
 if(!idle(o))return 0;
 /* A failed enable transport may still have reached the device. */
 o->sequence=seq;o->started=1;
 return wr(o,1,1)&&barrier(o);
}
static g1_status status(void *v,uint32_t *seq){
 g1_owner *o=v;uint32_t s=0;
 if(!o->started||!seq||!rd(o,1,&s))return G1_UNKNOWN;
 *seq=o->sequence;
 if(s&0x7e000u)return G1_ERROR;
 if(s==0x1100)return G1_DONE;
 return G1_BUSY;
}
static uint64_t now(void *v){g1_owner *o=v;return o->port->now_us(o->port_ctx);}
static void waitstep(void *v){g1_owner *o=v;o->port->wait_step(o->port_ctx);}
static int quiet(void *v){
 g1_owner *o=v;
 if(!o->held||!o->port->fence(o->port_ctx,o->started)||!barrier(o)||!idle(o))return 0;
 o->started=0;return 1;
}
static void freebuf(void *v,g1_buffer *b){g1_owner *o=v;if(o->held&&!o->started)o->memory->free_buffer(o->memory_ctx,b);}
static int release(void *v){g1_owner *o=v;if(!o->held||o->started||!o->port->release(o->port_ctx))return 0;o->held=0;return 1;}
const g1_backend g1_owner_backend={claim,initialize,alloc,valid,syncbuf,address,submit,status,now,waitstep,quiet,freebuf,release};
