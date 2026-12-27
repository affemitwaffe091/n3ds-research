#include "evidence.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {FILE*f;int allowed,fail_after,calls;unsigned creates;} ctx;
static int permit(void*v){return ((ctx*)v)->allowed;}
static int create(void*v,uint32_t id){ctx*c=v;char f[32];snprintf(f,sizeof f,"S%06u.BIN",id);c->creates++;c->calls=0;c->f=fopen(f,"wbx");return c->f!=NULL;}
static int write_bytes(void*v,const void*p,size_t n){ctx*c=v;if(c->fail_after&&++c->calls==c->fail_after)return 0;return fwrite(p,1,n,c->f)==n;}
static int sync_file(void*v){return fflush(((ctx*)v)->f)==0;}
static int close_file(void*v){ctx*c=v;int rc=fclose(c->f);c->f=NULL;return rc==0;}
int main(void){
 ctx c={0};evidence_sink s={&c,permit,create,write_bytes,sync_file,close_file};
 const char*m="{\"origin\":\"synthetic\",\"kind\":\"storage-selftest\",\"fixture\":\"tiny\",\"duration_us\":4}";
 unsigned char b[]={1,2,3,4,5,6};
 assert(evidence_export(&s,1,m,strlen(m),b,sizeof b)==EV_UNSAFE&&c.creates==0);
 c.allowed=1;
 assert(!evidence_export(&s,1,m,strlen(m),b,sizeof b));
 assert(evidence_export(&s,1,m,strlen(m),b,sizeof b)==EV_CREATE);
 c.fail_after=3;
 assert(evidence_export(&s,2,m,strlen(m),b,sizeof b)==EV_WRITE);
 c.fail_after=0;
 assert(!evidence_export(&s,3,m,strlen(m),b,sizeof b));
 puts("PASS no writes without permission, exclusive files, partial failure, subsequent independent record");
 return 0;
}
