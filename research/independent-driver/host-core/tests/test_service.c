#include "g1_service.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
/* Host-only synthetic engine. No MMIO, no physical DMA, no oracle injection.
 * A completed job fills the output with a recognizable synthetic pattern. */
typedef struct {
 pthread_mutex_t gate;pthread_cond_t wake;
 int block,entered,go,never,fail_quiet,held,active;
 unsigned allocs,frees,starts;
 uint32_t sequence;uint64_t time;g1_buffer *dst;
} engine;
static void lk(void *p){assert(!pthread_mutex_lock(p));}
static void ul(void *p){assert(!pthread_mutex_unlock(p));}
static int claim(void *p){engine *e=p;if(e->held)return 0;e->held=1;return 1;}
static int init(void *p){return ((engine*)p)->held;}
static int alloc(void *p,size_t n,g1_buffer *b){
 engine *e=p;assert(e->held&&!e->active);
 b->data=calloc(1,n);if(!b->data)return 0;
 b->size=n;b->token=++e->allocs;return 1;
}
static int valid(void *p,const g1_buffer *b){return ((engine*)p)->held&&b->data&&b->size&&b->token;}
static int syncbuf(void *p,g1_buffer *b,int dev){(void)dev;return valid(p,b);}
static int address(void *p,const g1_buffer *b,uint32_t *a){if(!valid(p,b))return 0;*a=0x10000u+((uint32_t)b->token%3u)*0x10000u;return 1;}
static int submit(void *p,const g1_idr *i,const g1_config *c,const g1_buffer *in,size_t n,g1_buffer *out,const g1_buffer *aux,uint32_t seq){
 engine *e=p;assert(e->held&&!e->active&&i->width==64&&n==1858&&aux->size>=4040);
 assert(!memcmp(in->data,"\0\0\1",3)&&!(c->valid&2));
 e->sequence=seq;e->dst=out;e->active=1;e->starts++;
 lk(&e->gate);e->entered=1;assert(!pthread_cond_broadcast(&e->wake));
 while(e->block&&!e->go)assert(!pthread_cond_wait(&e->wake,&e->gate));
 ul(&e->gate);return 1;
}
static g1_status status(void *p,uint32_t *seq){
 engine *e=p;assert(e->active);*seq=e->sequence;
 if(e->never)return G1_BUSY;
 memset(e->dst->data,0x6d,G1_PIXELS);return G1_DONE;
}
static uint64_t now(void *p){return ((engine*)p)->time;}
static void waitstep(void *p){((engine*)p)->time+=100;}
static int quiet(void *p){engine *e=p;if(e->fail_quiet)return 0;e->active=0;return 1;}
static void dispose(void *p,g1_buffer *b){engine *e=p;assert(!e->active&&e->held);free(b->data);memset(b,0,sizeof *b);e->frees++;}
static int release(void *p){engine *e=p;assert(!e->active&&e->held);e->held=0;return 1;}
static const g1_backend ops={claim,init,alloc,valid,syncbuf,address,submit,status,now,waitstep,quiet,dispose,release};
static g1_service s;static engine e={.gate=PTHREAD_MUTEX_INITIALIZER,.wake=PTHREAD_COND_INITIALIZER};
static pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
static void *worker(void *p){assert(g1s_worker_step(p)==G1S_OK);return NULL;}
static void wait_gate(void){lk(&e.gate);while(!e.entered)assert(!pthread_cond_wait(&e.wake,&e.gate));ul(&e.gate);}
static void release_gate(void){lk(&e.gate);e.go=1;assert(!pthread_cond_broadcast(&e.wake));ul(&e.gate);}
static void transfer(int fd,void *buf,size_t n,int writing){
 unsigned char *p=buf;while(n){ssize_t z=writing?write(fd,p,n):read(fd,p,n);assert(z>0);p+=z;n-=(size_t)z;}
}
int main(void){
 uint8_t fixture[4096],recvbuf[4096],output[G1_PIXELS];FILE *f=fopen("fixtures/v019-idr64.264","rb");assert(f);
 size_t n=fread(fixture,1,sizeof fixture,f);fclose(f);assert(n==2450);
 assert(g1s_init(&s,(g1s_lock){lk,ul,&mutex},&ops,&e)==G1S_OK);
 /* A real separate host client process supplies bytes then exits while
  * the service worker is blocked in a synthetic active operation. */
 int fd[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
 pid_t child=fork();assert(child>=0);
 if(!child){close(fd[0]);transfer(fd[1],fixture,n,1);char ack;transfer(fd[1],&ack,1,0);close(fd[1]);_exit(ack=='Y'?0:1);}
 close(fd[1]);transfer(fd[0],recvbuf,n,0);
 uint64_t session,job,other;
 assert(g1s_connect(&s,&session)==G1S_OK);
 assert(g1s_submit(&s,session,recvbuf,n,1000,&job)==G1S_OK);
 memset(recvbuf,0,n); /* caller staging is disposable */
 e.block=1;pthread_t t;assert(!pthread_create(&t,NULL,worker,&s));wait_gate();
 char ack='Y';transfer(fd[0],&ack,1,1);assert(read(fd[0],&ack,1)==0);close(fd[0]);
 int exitstatus;assert(waitpid(child,&exitstatus,0)==child&&WIFEXITED(exitstatus)&&WEXITSTATUS(exitstatus)==0);
 assert(g1s_disconnect(&s,session)==G1S_OK);
 assert(e.active&&e.held&&e.allocs==3&&e.frees==0);
 assert(g1s_connect(&s,&other)==G1S_BUSY);
 g1s_report r;assert(g1s_query(&s,session,job,&r)==G1S_SESSION);
 puts("PASS separate client process exit while worker active: all 3 engine buffers retained, no new client admitted");
 release_gate();assert(!pthread_join(t,NULL));assert(!e.active&&!e.held&&e.allocs==e.frees);
 puts("PASS orphan completion: worker drains, releases all buffers and discards undeliverable output");
 assert(g1s_connect(&s,&other)==G1S_OK&&other!=session);
 assert(g1s_submit(&s,other,fixture,n,1000,&job)==G1S_OK);
 e.block=0;assert(g1s_worker_step(&s)==G1S_OK);
 assert(g1s_collect(&s,other,job,output,sizeof output,&r)==G1S_OK&&r.result==G1_OK&&r.bytes==sizeof output);
 for(size_t j=0;j<sizeof output;j++)assert(output[j]==0x6d);
 puts("PASS subsequent client receives only its own synthetic completed result");
 assert(g1s_submit(&s,other,fixture,n,1000,&job)==G1S_OK);
 e.never=1;e.fail_quiet=1;assert(g1s_worker_step(&s)==G1S_OK);
 assert(g1s_query(&s,other,job,&r)==G1S_OK&&r.state==G1S_QUARANTINE&&r.result==G1_RECOVERY&&r.bytes==0);
 assert(g1s_collect(&s,other,job,output,sizeof output,&r)==G1S_NOT_READY);
 assert(g1s_disconnect(&s,other)==G1S_OK);
 unsigned retained=e.allocs-e.frees;assert(retained==3&&e.active&&e.held);
 assert(g1s_connect(&s,&session)==G1S_BUSY);
 assert(g1s_worker_recover(&s)==G1S_OK&&e.allocs-e.frees==3);
 g1s_request_stop(&s);assert(!g1s_can_stop(&s));
 puts("PASS timeout + failed recovery + disconnect: quarantine survives; shutdown refused");
 e.fail_quiet=0;assert(g1s_worker_recover(&s)==G1S_OK);
 assert(e.allocs==e.frees&&!e.active&&!e.held&&g1s_can_stop(&s));
 assert(g1s_connect(&s,&session)==G1S_STOPPING);
 puts("PASS supervisor recovery: successful mock quiescence permits reclaim and service shutdown");
 puts("Host synthetic engine only; no physical independent decoding or platform recovery validation.");
 return 0;
}
