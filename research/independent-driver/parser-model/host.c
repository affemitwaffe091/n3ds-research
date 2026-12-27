#include "parser_events.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef struct {const char*stem;unsigned jobs,outputs,bad;unsigned *order;size_t count;} Check;
static int job(void *ctx,const ParserJob *p){
 Check*c=ctx;char path[512];unsigned char regs[240],aux[4040];FILE*f;
 snprintf(path,sizeof path,"%s-%03u-regs.bin",c->stem,c->jobs);
 f=fopen(path,"rb");if(!f)return 0;
 int good=fread(regs,1,sizeof regs,f)==sizeof regs&&!memcmp(regs,p->config,sizeof regs);fclose(f);
 snprintf(path,sizeof path,"%s-%03u-aux.bin",c->stem,c->jobs);
 f=fopen(path,"rb");if(!f)return 0;
 good=good&&fread(aux,1,sizeof aux,f)==sizeof aux&&p->auxiliary_bytes==sizeof aux&&!memcmp(aux,p->auxiliary,sizeof aux);fclose(f);
 if(!good)c->bad++;
 c->jobs++;return good;
}
static int picture(void *ctx,unsigned id,unsigned w,unsigned h){
 Check*c=ctx;int good=c->outputs<c->count&&c->order[c->outputs]==id&&w==1920&&h==1088;
 if(!good)c->bad++;
 c->outputs++;return good;
}
static void run(const char*stem){
 char path[512],line[512];unsigned order[4096],n=0;FILE*f;
 snprintf(path,sizeof path,"%s.log",stem);f=fopen(path,"r");assert(f);
 while(fgets(line,sizeof line,f)){unsigned id,w,h;if(sscanf(line,"picture %u %u %u",&id,&w,&h)==3){assert(n<4096&&w==1920&&h==1088);order[n++]=id;}}
 fclose(f);assert(n);
 Check c={stem,0,0,0,order,n};ParserEvents e={job,picture,&c};assert(parser_begin(384u*1024u,&e));
 snprintf(path,sizeof path,"%s.pack",stem);f=fopen(path,"rb");assert(f);
 unsigned char*p=malloc(384u*1024u);assert(p);unsigned id=0;uint32_t len;
 while(fread(&len,4,1,f)==1){assert(len&&len<=384u*1024u&&fread(p,1,len,f)==len);if(!parser_feed(p,len,id++)){fprintf(stderr,"failed %s packet %u, jobs %u, outputs %u\n",stem,id-1,c.jobs,c.outputs);abort();}}
 assert(!ferror(f));fclose(f);free(p);
 ParserStats s;assert(parser_end(&s));assert(s.dispatches==n&&s.outputs==n&&!s.errors&&s.allocations==s.frees&&!c.bad);
 printf("%s packets %u dispatches %u outputs %u errors %u alloc/free %u/%u peak %u\n",stem,id,s.dispatches,s.outputs,s.errors,s.allocations,s.frees,s.peak_live);
}
int main(void){
 run("../genuine-fulltrace/full");run("../realtrace/temporal");run("../genuine-fulltrace/full");
 return 0;
}
