#include "mvc_stream.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef struct {FILE*a,*b;unsigned count;uint8_t *scratch;int reject;} ctx;
static int pair(void*v,unsigned w,unsigned h,int64_t order,const uint8_t*a,const uint8_t*b,size_t n){
 ctx*c=v;(void)order;
 if(c->reject)return 0;
 assert(w==640&&h==480&&n==460800);
 assert(fread(c->scratch,1,n,c->a)==n&&!memcmp(c->scratch,a,n));
 assert(fread(c->scratch,1,n,c->b)==n&&!memcmp(c->scratch,b,n));
 c->count++;return 1;
}
static void run(const char*root,size_t chunk,int reject,int small){
 char path[512];ctx c={.reject=reject};mvc_stream*s=NULL;
 snprintf(path,sizeof path,"%s/MVCDS-4.264",root);FILE*f=fopen(path,"rb");assert(f);
 snprintf(path,sizeof path,"%s/base.nv12",root);c.a=fopen(path,"rb");assert(c.a);
 snprintf(path,sizeof path,"%s/dependent.nv12",root);c.b=fopen(path,"rb");assert(c.b);
 c.scratch=malloc(460800);uint8_t*buf=malloc(chunk);assert(c.scratch&&buf);
 assert(!mvc_stream_open(&s,131072,small?320*240:640*480,pair,&c));
 int rc=0;size_t n;
 while(!rc&&(n=fread(buf,1,chunk,f)))rc=mvc_stream_feed(s,buf,n);
 if(!rc)rc=mvc_stream_finish(s);
 if(reject||small){assert(rc==(small?MVC_LIMIT:MVC_CALLBACK)&&mvc_stream_feed(s,NULL,0)==rc&&c.count==0);}
 else {assert(!rc&&c.count==9&&fgetc(c.a)==EOF&&fgetc(c.b)==EOF);
 assert(mvc_stream_finish(s)==MVC_STATE);}
 mvc_stream_close(&s);assert(!s);
 fclose(f);fclose(c.a);fclose(c.b);free(c.scratch);free(buf);
 printf("chunk=%zu pairs=%u %s\n",chunk,c.count,small?"output size rejection passed":reject?"callback rejection passed":"both views exact");
}
int main(int argc,char**argv){
 assert(argc==2);
 size_t chunks[]={1,2,7,63,512,4096,65536};
 for(size_t i=0;i<sizeof chunks/sizeof chunks[0];i++)run(argv[1],chunks[i],0,0);
 run(argv[1],4096,1,0);
 run(argv[1],4096,0,1);
 mvc_stream*s=NULL;ctx c={0};
 assert(!mvc_stream_open(&s,8,640*480,pair,&c));
 uint8_t bad[]={0,0,1,7,2,3,4,5,6,7,8,9};
 assert(mvc_stream_feed(s,bad,sizeof bad)==MVC_LIMIT);
 mvc_stream_close(&s);
 assert(!mvc_stream_open(&s,128,640*480,pair,&c));
 assert(mvc_stream_feed(s,(const uint8_t*)"bad",3)==MVC_FORMAT);mvc_stream_close(&s);
 assert(!mvc_stream_open(&s,128,640*480,pair,&c));
 assert(mvc_stream_finish(s)==MVC_FORMAT);mvc_stream_close(&s);
 puts("bounded framing and terminal state tests passed");
 return 0;
}
