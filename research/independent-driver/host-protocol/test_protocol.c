
#include <assert.h>
#include <stdio.h>
#include "protocol.h"
static unsigned calls, fail;
static int engine(const unsigned char *src,unsigned n,unsigned char *out) {
 assert(n==MAX_FRAME); ++calls;
 for(unsigned i=0;i<PIXELS;i++) out[i]=src[i%n];
 return !fail;
}
static void send(Session *s,uint32_t *p,unsigned id,unsigned n,unsigned want) {
 p[0]=MSG(id,n); dispatch(s,p,engine); assert(p[1]==want);
}
static void push(Session *s,uint32_t *p,unsigned off,unsigned n,unsigned char v,unsigned want) {
 p[1]=off;p[2]=n;memset(p+3,v,192);send(s,p,PUSH,2+(n+3)/4,want);
}
static void fill(Session *s,uint32_t *p,unsigned char v) {
 for(unsigned off=0;off<MAX_FRAME;){unsigned n=MAX_FRAME-off;if(n>MAX_BLOCK)n=MAX_BLOCK;push(s,p,off,n,v,0);off+=n;}
}
static void check_output(Session *s,uint32_t *p,unsigned char v) {
 for(unsigned off=0;off<PIXELS;off+=MAX_BLOCK){
 p[1]=off;send(s,p,FETCH,1,0);assert(p[0]==MSG(FETCH,49));
 for(unsigned i=0;i<MAX_BLOCK;i++)assert(((unsigned char*)(p+2))[i]==v);
 }
}
int main(void) {
 Session s={0};uint32_t p[64]={0};
 send(&s,p,HELLO,0,0);assert(p[2]==API_VERSION&&p[3]==MANAGED);
 send(&s,p,DECODE,0,1);p[1]=0;send(&s,p,FETCH,1,1);
 push(&s,p,4,4,1,1);assert(!s.used);
 push(&s,p,0,0,1,1);assert(!s.used);
 p[1]=0;p[2]=193;send(&s,p,PUSH,3,1);assert(!s.used);
 p[1]=0;p[2]=4;send(&s,p,PUSH,4,1);assert(!s.used);
 push(&s,p,0,4,0x33,0);assert(s.used==4);
 push(&s,p,0,4,0x77,1);assert(s.used==4&&s.input[0]==0x33);
 send(&s,p,DECODE,0,1);assert(!calls);
 puts("PASS order, size, malformed header, incomplete decode, unavailable output");
 /* Model the existing server's disconnect clearing; kernel IPC not tested. */
 memset(&s,0,sizeof s);
 push(&s,p,4,4,0x99,1);assert(!s.used);
 fill(&s,p,0x45);assert(s.used==MAX_FRAME);
 push(&s,p,MAX_FRAME,1,1,1);
 send(&s,p,DECODE,0,0);assert(s.ready&&calls==1);
 send(&s,p,DECODE,0,1);assert(calls==1);
 push(&s,p,0,4,1,1);
 p[1]=1;send(&s,p,FETCH,1,1);p[1]=PIXELS;send(&s,p,FETCH,1,1);
 p[1]=UINT32_MAX;send(&s,p,FETCH,1,1);
 check_output(&s,p,0x45);
 puts("PASS full decode, duplicate rejection, all 32 output blocks, invalid fetch");
 memset(&s,0,sizeof s);p[1]=0;send(&s,p,FETCH,1,1);
 fill(&s,p,0x72);fail=1;send(&s,p,DECODE,0,2);assert(!s.ready&&calls==2);
 p[1]=0;send(&s,p,FETCH,1,1);
 send(&s,p,RESET_JOB,0,0);assert(!s.used&&!s.ready);
 for(unsigned i=0;i<PIXELS;i++)assert(s.output[i]==0);
 fail=0;fill(&s,p,0x81);send(&s,p,DECODE,0,0);assert(calls==3);check_output(&s,p,0x81);
 send(&s,p,RESET_JOB,0,0);
 puts("PASS disconnect state model, engine failure, reset, distinct later output");
 /* Deterministic varied malformed requests, no physical backend. */
 unsigned r=12345;
 for(unsigned i=0;i<10000;i++){r=r*1664525u+1013904223u;p[0]=r;r=r*1664525u+1013904223u;p[1]=r;r=r*1664525u+1013904223u;p[2]=r;dispatch(&s,p,engine);assert(s.used<=MAX_FRAME);}
 assert(calls==3);puts("PASS 10000 malformed-header smoke cases");
 return 0;
}
