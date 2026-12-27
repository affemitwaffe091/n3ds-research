#include "mvc_stream.h"
#include "edge264.h"
#include <stdlib.h>
#include <string.h>
struct mvc_stream {
 Edge264Decoder *dec;
 uint8_t *nal,*pair;
 size_t used,zeros,cap,pixels,pair_bytes;
 int seen,finished,error,have_order;
 int64_t last_order;
 unsigned count;
 mvc_pair_cb cb;void *ctx;
};
static int fail(mvc_stream*s,int e){s->error=e;return e;}
static int pack(uint8_t *dst,const uint8_t *const planes[3],const Edge264Format*f){
 size_t w=f->width,h=f->height;
 if(!planes[0]||!planes[1]||!planes[2]||f->stride_luma<w||f->stride_chroma<w/2)return 0;
 for(size_t y=0;y<h;y++)memcpy(dst+y*w,planes[0]+y*f->stride_luma,w);
 dst+=w*h;
 for(size_t y=0;y<h/2;y++)for(size_t x=0;x<w/2;x++){
  dst[y*w+2*x]=planes[1][y*f->stride_chroma+x];
  dst[y*w+2*x+1]=planes[2][y*f->stride_chroma+x];
 }
 return 1;
}
static int drain(mvc_stream*s){
 Edge264Frame f;
 for(;;){
  int rc=edge264_get_frame(s->dec,&f);
  if(rc==EDGE264_NOFRAME||rc==EDGE264_WOULDBLOCK)return 0;
  if(rc)return fail(s,MVC_DECODE);
  size_t w=f.fmt.width,h=f.fmt.height;
  if(!w||!h||w%2||h%2||f.fmt.bit_depth!=8||f.fmt.chroma_format_idc!=1||!f.fmt.is_mvc||
   (f.frame_flags&(EDGE264_FRM_CONCEALED|EDGE264_FRM_BADREFERENCE|EDGE264_FRM_OUTOFORDER|EDGE264_FRM_INTERLACED)))return fail(s,MVC_FORMAT);
  if(w>s->pixels/h)return fail(s,MVC_LIMIT);
  size_t bytes=w*h*3/2;
  if(s->have_order&&f.display_order<=s->last_order)return fail(s,MVC_FORMAT);
  if(bytes!=s->pair_bytes){
   uint8_t*q=realloc(s->pair,bytes*2);if(!q)return fail(s,MVC_MEMORY);
   s->pair=q;s->pair_bytes=bytes;
  }
  if(!pack(s->pair,f.samples,&f.fmt)||!pack(s->pair+bytes,f.samples_mvc,&f.fmt))return fail(s,MVC_FORMAT);
  if(!s->cb(s->ctx,(unsigned)w,(unsigned)h,f.display_order,s->pair,s->pair+bytes,bytes))return fail(s,MVC_CALLBACK);
  s->last_order=f.display_order;s->have_order=1;s->count++;
 }
}
static int emit(mvc_stream*s){
 if(!s->used||(s->nal[0]&128))return fail(s,MVC_FORMAT);
 memset(s->nal+s->used,0,64);
 int rc=edge264_decode_nal(s->dec,s->nal,s->used,NULL,NULL);
 s->used=0;
 if(rc)return fail(s,MVC_DECODE);
 return drain(s);
}
int mvc_stream_open(mvc_stream**out,size_t max_nal,size_t max_pixels,mvc_pair_cb cb,void*ctx){
 if(!out)return MVC_ARGUMENT;
 *out=NULL;
 if(!cb||!max_nal||max_nal>4*1024*1024||!max_pixels||max_pixels>1920*1088)return MVC_ARGUMENT;
 mvc_stream*s=calloc(1,sizeof *s);if(!s)return MVC_MEMORY;
 s->cap=max_nal;s->pixels=max_pixels;s->cb=cb;s->ctx=ctx;
 s->nal=malloc(max_nal+64);
 Edge264Settings set={.n_threads=1,.max_level=42};
 if(!s->nal||edge264_open(&s->dec,&set)){mvc_stream_close(&s);return MVC_MEMORY;}
 *out=s;return 0;
}
int mvc_stream_feed(mvc_stream*s,const uint8_t*p,size_t n){
 if(!s||(!p&&n))return MVC_ARGUMENT;
 if(s->error)return s->error;
 if(s->finished)return MVC_STATE;
 for(size_t j=0;j<n;j++){
  unsigned v=p[j];
  if(v==0){if(s->zeros==s->cap)return fail(s,MVC_LIMIT);s->zeros++;continue;}
  if(v==1&&s->zeros>=2){
   if(s->seen){int rc=emit(s);if(rc)return rc;}
   s->seen=1;s->zeros=0;continue;
  }
  if(!s->seen)return fail(s,MVC_FORMAT);
  if(s->used>=s->cap||s->zeros>s->cap-s->used-1)return fail(s,MVC_LIMIT);
  memset(s->nal+s->used,0,s->zeros);s->used+=s->zeros;s->zeros=0;
  s->nal[s->used++]=(uint8_t)v;
 }
 return 0;
}
int mvc_stream_finish(mvc_stream*s){
 if(!s)return MVC_ARGUMENT;
 if(s->error)return s->error;
 if(s->finished)return MVC_STATE;
 s->finished=1;
 if(!s->seen)return fail(s,MVC_FORMAT);
 int rc=emit(s);if(rc)return rc;
 edge264_end_stream(s->dec);rc=drain(s);
 return rc?rc:(s->count?0:fail(s,MVC_FORMAT));
}
void mvc_stream_close(mvc_stream**pp){
 if(!pp||!*pp)return;
 mvc_stream*s=*pp;
 if(s->dec)edge264_close(&s->dec);
 free(s->nal);free(s->pair);free(s);*pp=NULL;
}
