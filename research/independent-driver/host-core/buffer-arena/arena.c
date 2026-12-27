
#include "arena.h"
#include <string.h>
#define PAGE ((size_t)G1_ARENA_PAGE)
static int slot(const g1_arena *a,const g1_buffer *b){
 if(!a||!a->initialized||!b||!b->data||!b->token)return -1;
 for(unsigned i=0;i<G1_ARENA_SLOTS;i++)
  if(a->slots[i].data==b->data&&a->slots[i].size==b->size&&a->slots[i].token==b->token)return (int)i;
 return -1;
}
int g1_arena_init(g1_arena *a,void *base,size_t size,g1_arena_sync_fn sync,void *ctx){
 if(!a||a->initialized||!base||!sync||size<PAGE||size%PAGE||
    (uintptr_t)base%PAGE||size>UINTPTR_MAX-(uintptr_t)base)return 0;
 *a=(g1_arena){.base=base,.size=size,.sync=sync,.sync_ctx=ctx,.initialized=1};
 return 1;
}
int g1_arena_alloc(g1_arena *a,size_t n,g1_buffer *out){
 if(!out)return 0;
 *out=(g1_buffer){0};
 if(!a||!a->initialized||a->quarantined||!n||n>a->size||
    n>SIZE_MAX-(PAGE-1)||a->generation==UINTPTR_MAX)return 0;
 size_t need=(n+PAGE-1)&~(PAGE-1);
 unsigned k=0;
 while(k<G1_ARENA_SLOTS&&a->slots[k].data)k++;
 if(k==G1_ARENA_SLOTS||need>a->size)return 0;
 for(size_t off=0;off<=a->size-need;){
  size_t end=off+need,skip=off;
  for(unsigned j=0;j<G1_ARENA_SLOTS;j++){
   if(!a->slots[j].data)continue;
   size_t start=(unsigned char*)a->slots[j].data-a->base;
   size_t stop=start+a->slots[j].size;
   if(off<stop&&start<end&&stop>skip)skip=stop;
  }
  if(skip!=off){off=skip;continue;}
  g1_buffer b={a->base+off,need,++a->generation};
  memset(b.data,0,need);
  a->slots[k]=b;a->requested[k]=n;*out=b;return 1;
 }
 return 0;
}
int g1_arena_valid(const g1_arena *a,const g1_buffer *b){return slot(a,b)>=0;}
int g1_arena_sync(g1_arena *a,g1_buffer *b,int for_device){
 return slot(a,b)>=0&&!a->quarantined&&
  (for_device==0||for_device==1)&&a->sync(a->sync_ctx,b->data,b->size,for_device);
}
int g1_arena_release(g1_arena *a,g1_buffer *b){
 int i=slot(a,b);
 if(i<0||a->quarantined)return 0;
 memset(b->data,0,b->size);
 a->slots[i]=(g1_buffer){0};a->requested[i]=0;*b=(g1_buffer){0};return 1;
}
void g1_arena_quarantine(g1_arena *a){if(a&&a->initialized)a->quarantined=1;}
int g1_arena_confirm_idle(g1_arena *a,int platform_confirmed){
 if(!a||!a->initialized||platform_confirmed!=1)return 0;
 a->quarantined=0;return 1;
}
int g1_arena_empty(const g1_arena *a){
 if(!a||!a->initialized||a->quarantined)return 0;
 for(unsigned i=0;i<G1_ARENA_SLOTS;i++)if(a->slots[i].data)return 0;
 return 1;
}
