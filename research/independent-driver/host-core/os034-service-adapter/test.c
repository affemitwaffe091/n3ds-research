
#define main previous_test_main
#include "../tests/test_service.c"
#undef main
#include "adapter.h"
static g1_wire w,otherw;
static uint32_t p[64];
static void cmd(unsigned id,unsigned n,g1s_result want){
 p[0]=W_MSG(id,n);wire_dispatch(&w,p);assert((int32_t)p[1]==want);
}
static void fill(const unsigned char *b){
 for(unsigned off=0;off<W_FRAME;){unsigned n=W_FRAME-off;if(n>W_BLOCK)n=W_BLOCK;
 p[1]=off;p[2]=n;memcpy(p+3,b+off,n);cmd(W_PUSH,2+(n+3)/4,G1S_OK);off+=n;}
}
int main(void){
 unsigned char fixture[W_FRAME];FILE *f=fopen("fixtures/v019-idr64.264","rb");assert(f);
 assert(fread(fixture,1,sizeof fixture,f)==sizeof fixture);fclose(f);
 assert(g1s_init(&s,(g1s_lock){lk,ul,&mutex},&ops,&e)==G1S_OK);
 assert(wire_connect(&w,&s)==G1S_OK);cmd(W_HELLO,0,G1S_OK);assert(p[2]==W_VERSION);
 fill(fixture);cmd(W_SUBMIT,0,G1S_OK);assert(w.job&&!w.used);cmd(W_POLL,0,G1S_OK);assert(p[2]==G1S_QUEUED);
 cmd(W_RESET,0,G1S_BUSY);p[1]=0;cmd(W_FETCH,1,G1S_INVALID);
 e.block=1;pthread_t t;assert(!pthread_create(&t,NULL,worker,&s));wait_gate();
 cmd(W_POLL,0,G1S_OK);assert(p[2]==G1S_RUNNING);
 assert(wire_disconnect(&w)==G1S_OK);assert(wire_connect(&otherw,&s)==G1S_BUSY);
 assert(e.active&&e.frees==0);release_gate();assert(!pthread_join(t,NULL));
 assert(e.allocs==e.frees);puts("PASS IPC adapter: active disconnect retains engine allocations, then drains");
 assert(wire_connect(&w,&s)==G1S_OK);p[1]=0;cmd(W_FETCH,1,G1S_INVALID);
 fill(fixture);cmd(W_SUBMIT,0,G1S_OK);e.block=0;assert(g1s_worker_step(&s)==G1S_OK);
 cmd(W_POLL,0,G1S_OK);assert(p[2]==G1S_COMPLETE&&p[4]==G1_PIXELS&&w.ready&&!w.job);
 for(unsigned off=0;off<G1_PIXELS;off+=W_BLOCK){p[1]=off;cmd(W_FETCH,1,G1S_OK);
 for(unsigned j=0;j<W_BLOCK;j++)assert(((unsigned char*)(p+2))[j]==0x6d);}
 cmd(W_RESET,0,G1S_OK);assert(!w.ready);puts("PASS queued submit, status, collection, all output blocks, reset");
 fill(fixture);cmd(W_SUBMIT,0,G1S_OK);e.never=1;e.fail_quiet=1;assert(g1s_worker_step(&s)==G1S_OK);
 cmd(W_POLL,0,G1S_OK);assert(p[2]==G1S_QUARANTINE&&p[4]==0&&w.job);
 cmd(W_RESET,0,G1S_BUSY);p[1]=0;cmd(W_FETCH,1,G1S_INVALID);
 assert(wire_disconnect(&w)==G1S_OK);assert(wire_connect(&otherw,&s)==G1S_BUSY);
 e.fail_quiet=0;assert(g1s_worker_recover(&s)==G1S_OK);assert(e.allocs==e.frees);
 assert(wire_connect(&w,&s)==G1S_OK);assert(wire_disconnect(&w)==G1S_OK);
 puts("PASS timeout quarantine inaccessible to client; supervisor-only recovery permits new session");
 return 0;
}
