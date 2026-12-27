
#include "arena.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static _Alignas(4096) unsigned char storage[32*4096];
typedef struct {unsigned calls; int fail;} Cache;
static int cache(void *v,void *p,size_t n,int dir){
 Cache *c=v;assert((uintptr_t)p%4096==0&&n%4096==0&&(dir==0||dir==1));c->calls++;
 return !c->fail;
}
int main(void){
 g1_arena a={0};Cache c={0};g1_buffer b[4]={0},x={0};
 assert(!g1_arena_init(&a,storage+1,sizeof storage-1,cache,&c));
 assert(g1_arena_init(&a,storage,sizeof storage,cache,&c));
 assert(!g1_arena_init(&a,storage,sizeof storage,cache,&c));
 assert(!g1_arena_alloc(&a,0,&x));
 assert(!g1_arena_alloc(&a,SIZE_MAX,&x));
 assert(g1_arena_alloc(&a,1922,&b[0])&&b[0].size==4096);
 assert(g1_arena_alloc(&a,G1_DST_BYTES,&b[1])&&b[1].size==8192);
 assert(g1_arena_alloc(&a,G1_AUX_BYTES,&b[2])&&b[2].size==4096);
 assert(b[0].data==storage&&b[1].data==storage+4096&&b[2].data==storage+12288);
 assert(g1_arena_alloc(&a,4096,&b[3])&&!g1_arena_alloc(&a,4096,&x));
 puts("PASS aligned nonoverlapping stream, output, aux and spare allocations");
 assert(g1_arena_sync(&a,&b[0],1)&&g1_arena_sync(&a,&b[1],0)&&c.calls==2);
 c.fail=1;assert(!g1_arena_sync(&a,&b[2],1));c.fail=0;
 g1_buffer stale=b[1];memset(b[1].data,0xab,b[1].size);
 assert(g1_arena_release(&a,&b[1])&&!g1_arena_valid(&a,&stale));
 assert(g1_arena_alloc(&a,4097,&b[1])&&b[1].data==stale.data&&b[1].token!=stale.token);
 for(size_t i=0;i<b[1].size;i++)assert(!((unsigned char*)b[1].data)[i]);
 assert(!g1_arena_release(&a,&stale));
 puts("PASS cache failure propagation, cleared reuse, stale-token rejection");
 g1_arena_quarantine(&a);
 assert(!g1_arena_release(&a,&b[0])&&!g1_arena_alloc(&a,1,&x));
 assert(!g1_arena_sync(&a,&b[0],1)&&!g1_arena_confirm_idle(&a,0));
 assert(!g1_arena_empty(&a)&&g1_arena_valid(&a,&b[0]));
 assert(g1_arena_confirm_idle(&a,1));
 for(unsigned i=0;i<4;i++)assert(g1_arena_release(&a,&b[i]));
 assert(g1_arena_empty(&a));
 puts("PASS quarantine retains storage until explicit platform confirmation");
 for(unsigned i=0;i<10000;i++){
  unsigned k=i%4;assert(g1_arena_alloc(&a,1+(i%8000),&b[k]));
  assert(g1_arena_valid(&a,&b[k]));assert(g1_arena_release(&a,&b[k]));
 }
 assert(g1_arena_empty(&a));
 assert(g1_arena_alloc(&a,sizeof storage,&x)&&x.size==sizeof storage);
 assert(!g1_arena_alloc(&a,1,&b[0]));assert(g1_arena_release(&a,&x));
 puts("PASS 10000 reuse cycles, full-capacity allocation and exhaustion");
 return 0;
}
