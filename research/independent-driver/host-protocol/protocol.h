#pragma once
#include <stdint.h>
#include <string.h>
enum {HELLO=1,PUSH=2,DECODE=3,FETCH=4,RESET_JOB=5,MAX_BLOCK=192,MAX_FRAME=2450,PIXELS=6144,API_VERSION=1,MANAGED=1};
#define MSG(id,n) (((unsigned)(id)<<16)|((unsigned)(n)<<6))
typedef struct { unsigned used,ready; unsigned char input[MAX_FRAME],output[PIXELS]; } Session;
typedef int (*decode_fn)(const unsigned char*,unsigned,unsigned char*);
static void dispatch(Session *s,uint32_t *p,decode_fn run){
 unsigned h=p[0],id=h>>16,err=1,count=0;
 if(h==MSG(HELLO,0)){p[2]=API_VERSION;p[3]=MANAGED;count=2;err=0;}
 else if(h==MSG(RESET_JOB,0)){memset(s,0,sizeof *s);err=0;}
 else if(id==PUSH&&!s->ready){
  unsigned n=p[2];
  if(n&&n<=MAX_BLOCK&&h==MSG(PUSH,2+(n+3)/4)&&p[1]==s->used&&n<=MAX_FRAME-s->used){
   memcpy(s->input+s->used,p+3,n);s->used+=n;err=0;
  }
 }else if(h==MSG(DECODE,0)&&s->used==MAX_FRAME&&!s->ready){
  s->ready=run(s->input,s->used,s->output)==1;err=s->ready?0:2;
 }else if(h==MSG(FETCH,1)&&s->ready&&p[1]<=PIXELS-MAX_BLOCK&&p[1]%MAX_BLOCK==0){
  unsigned off=p[1];memcpy(p+2,s->output+off,MAX_BLOCK);count=MAX_BLOCK/4;err=0;
 }
 p[0]=MSG(id,1+count);p[1]=err;
}
