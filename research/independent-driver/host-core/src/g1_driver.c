
#include "g1_driver.h"
#include <string.h>
#define INPUT_LIMIT 131072u
#define OUTPUT_SIZE G1_PIXELS
#define POLL_LIMIT 200000u
static int callbacks(const g1_backend *o){
 return o&&o->claim&&o->initialize&&o->allocate&&o->validate&&o->sync&&o->address&&o->submit_idr&&o->status&&o->now_us&&o->wait_step&&o->quiesce&&o->free_buffer&&o->release;
}
static void free_owned(g1_driver *d){
 if(d->aux.data)d->ops->free_buffer(d->ctx,&d->aux);
 if(d->out.data)d->ops->free_buffer(d->ctx,&d->out);
 if(d->in.data)d->ops->free_buffer(d->ctx,&d->in);
 memset(&d->aux,0,sizeof d->aux);memset(&d->out,0,sizeof d->out);memset(&d->in,0,sizeof d->in);
}
/* Every attempted submission, including a failed callback, may have initiated
 * DMA. Never release buffers or ownership until backend proves quiescence. */
static g1_result settle(g1_driver *d,g1_result result){
 if(!d->ops->quiesce(d->ctx)){d->state=G1_QUARANTINED;return G1_RECOVERY;}
 free_owned(d);d->state=G1_OWNED;return result;
}
static int profile_valid(g1_profile p){return p==G1_PROFILE_NINTENDO||p==G1_PROFILE_LINUX;}
g1_result g1_open_profile(g1_driver *d,const g1_backend *o,void *ctx,g1_profile profile){
 if(!d||!callbacks(o)||!profile_valid(profile))return G1_INVALID;
 if(d->state!=G1_CLOSED||d->claimed)return G1_STATE;
 d->ops=o;d->ctx=ctx;d->profile=profile;
 if(!o->claim(ctx))return G1_OWNERSHIP;
 d->claimed=1;d->state=G1_OWNED;
 if(!o->initialize(ctx)){
  if(!o->quiesce(ctx)||!o->release(ctx)){d->state=G1_QUARANTINED;return G1_RECOVERY;}
  d->claimed=0;d->state=G1_CLOSED;return G1_START;
 }
 return G1_OK;
}
g1_result g1_open(g1_driver *d,const g1_backend *o,void *ctx){return g1_open_profile(d,o,ctx,G1_PROFILE_NINTENDO);}
static int buffer_ok(const g1_prepare_ops *o,void *ctx,g1_buffer *b,size_t n){
 return b->data&&b->size>=n&&b->token&&o->validate(ctx,b);
}
static int nonoverlap(g1_buffer *a,g1_buffer *b){
 uintptr_t x=(uintptr_t)a->data,y=(uintptr_t)b->data;
 if(a->size>UINTPTR_MAX-x||b->size>UINTPTR_MAX-y)return 0;
 return a->token!=b->token&&(x+a->size<=y||y+b->size<=x);
}
static g1_result prepare_buffers(g1_prepared *p,const g1_prepare_ops *o,void *ctx,
 const uint8_t *data,size_t length,g1_profile profile){
 if(!profile_valid(profile))return G1_INVALID;
 g1_result r=g1_parse_idr(data,length,&p->idr);if(r!=G1_OK)return r;
 size_t n=p->idr.slice_length+(profile==G1_PROFILE_NINTENDO?3u:4u)+64;
 if(!o->allocate(ctx,n,&p->in)||!buffer_ok(o,ctx,&p->in,n))return G1_MEMORY;
 if(!o->allocate(ctx,G1_DST_BYTES,&p->out)||!buffer_ok(o,ctx,&p->out,G1_DST_BYTES)||!nonoverlap(&p->in,&p->out))return G1_MEMORY;
 if(!o->allocate(ctx,G1_AUX_BYTES,&p->aux)||!buffer_ok(o,ctx,&p->aux,G1_AUX_BYTES)||!nonoverlap(&p->in,&p->aux)||!nonoverlap(&p->out,&p->aux))return G1_MEMORY;
 if((profile==G1_PROFILE_NINTENDO?g1_prepare_observed_stream:g1_prepare_stream)(data,length,&p->idr,p->in.data,p->in.size,&p->stream_bytes)!=G1_OK||
 g1_prepare_aux(p->aux.data,p->aux.size)!=G1_OK)return G1_INVALID;
 memset(p->out.data,0,G1_DST_BYTES);
 if(!o->sync(ctx,&p->in,1)||!o->sync(ctx,&p->out,1)||!o->sync(ctx,&p->aux,1))return G1_SYNC;
 if(o->address){
  uint32_t i,d,a;
  if(!o->address(ctx,&p->in,&i)||!o->address(ctx,&p->out,&d)||!o->address(ctx,&p->aux,&a))return G1_MEMORY;
  return (profile==G1_PROFILE_NINTENDO?g1_generate_observed_config:g1_generate_config)(&p->idr,p->stream_bytes,(g1_dma_region){i,p->in.size},
   (g1_dma_region){d,p->out.size},(g1_dma_region){a,p->aux.size},&p->config);
 }
 return G1_OK;
}
void g1_discard_prepared(g1_prepared *p,const g1_prepare_ops *o,void *ctx){
 if(!p||!o||!o->free_buffer)return;
 if(p->aux.data)o->free_buffer(ctx,&p->aux);
 if(p->out.data)o->free_buffer(ctx,&p->out);
 if(p->in.data)o->free_buffer(ctx,&p->in);
 memset(p,0,sizeof *p);
}
g1_result g1_prepare_profile(g1_prepared *p,const g1_prepare_ops *o,void *ctx,
 const uint8_t *data,size_t length,g1_profile profile){
 if(!p||!o||!o->allocate||!o->validate||!o->sync||!o->address||!o->free_buffer||
 !data||length>INPUT_LIMIT||!profile_valid(profile))return G1_INVALID;
 if(p->in.data||p->out.data||p->aux.data)return G1_STATE;
 g1_result r=prepare_buffers(p,o,ctx,data,length,profile);
 if(r!=G1_OK)g1_discard_prepared(p,o,ctx);
 return r;
}
g1_result g1_prepare_only(g1_prepared *p,const g1_prepare_ops *o,void *ctx,const uint8_t *data,size_t length){return g1_prepare_profile(p,o,ctx,data,length,G1_PROFILE_NINTENDO);}
g1_result g1_decode_idr(g1_driver *d,const uint8_t *data,size_t length,uint8_t *output,size_t capacity,uint64_t timeout_us){
 if(!d||d->state!=G1_OWNED||!d->claimed)return G1_STATE;
 if(!data||!output||capacity<OUTPUT_SIZE||length>INPUT_LIMIT||!timeout_us||timeout_us>1000000u)return G1_INVALID;
 g1_prepare_ops o={.allocate=d->ops->allocate,.validate=d->ops->validate,.sync=d->ops->sync,.address=d->ops->address};
 g1_prepared p={0};
 g1_result r=prepare_buffers(&p,&o,d->ctx,data,length,d->profile);
 d->in=p.in;d->out=p.out;d->aux=p.aux;
 if(r!=G1_OK)return (p.in.data||p.out.data||p.aux.data)?settle(d,r):r;
 g1_idr idr=p.idr;size_t stream_bytes=p.stream_bytes;
 if(++d->sequence==0)++d->sequence;
 d->state=G1_RUNNING;
 uint64_t start=d->ops->now_us(d->ctx);
 if(!d->ops->submit_idr(d->ctx,&idr,&p.config,&d->in,stream_bytes,&d->out,&d->aux,d->sequence))return settle(d,G1_START);
 for(unsigned polls=0;polls<POLL_LIMIT;polls++){
  uint64_t now=d->ops->now_us(d->ctx);
  if(now<start||now-start>=timeout_us)return settle(d,G1_TIMEOUT);
  uint32_t seq=0;g1_status s=d->ops->status(d->ctx,&seq);
  if(s==G1_ERROR||s==G1_UNKNOWN)return settle(d,G1_HW);
  if(s==G1_DONE){
   if(seq!=d->sequence)return settle(d,G1_STALE);
   if(!d->ops->quiesce(d->ctx)){d->state=G1_QUARANTINED;return G1_RECOVERY;}
   if(!d->ops->sync(d->ctx,&d->out,0)){free_owned(d);d->state=G1_OWNED;return G1_SYNC;}
   memcpy(output,d->out.data,OUTPUT_SIZE);
   free_owned(d);d->state=G1_OWNED;return G1_OK;
  }
  d->ops->wait_step(d->ctx);
 }
 return settle(d,G1_TIMEOUT);
}
g1_result g1_close(g1_driver *d){
 if(!d)return G1_INVALID;
 if(d->state==G1_CLOSED)return G1_OK;
 if(!d->claimed)return G1_STATE;
 if(!d->ops->quiesce(d->ctx)){d->state=G1_QUARANTINED;return G1_RECOVERY;}
 free_owned(d);
 if(!d->ops->release(d->ctx)){d->state=G1_QUARANTINED;return G1_RECOVERY;}
 d->claimed=0;d->state=G1_CLOSED;return G1_OK;
}
