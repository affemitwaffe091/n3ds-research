#include "g1_service.h"
#include <string.h>
static void lock(g1_service *s){s->guard.lock(s->guard.ctx);}
static void unlock(g1_service *s){s->guard.unlock(s->guard.ctx);}
static int owner(g1_service *s,uint64_t session){return session&&session==s->session;}
static int same_job(g1_service *s,uint64_t job){return job&&job==s->job;}
static void clear_job(g1_service *s){
 memset(s->input,0,s->input_bytes);
 memset(s->output,0,sizeof s->output);
 s->input_bytes=0;s->job=0;s->timeout_us=0;s->result=G1_STATE;s->state=G1S_IDLE;
}
static void report(g1_service *s,g1s_report *r){
 r->state=s->state;
 r->result=(s->state==G1S_COMPLETE||s->state==G1S_QUARANTINE||s->state==G1S_RECOVERING)?s->result:G1_STATE;
 r->bytes=s->state==G1S_COMPLETE&&s->result==G1_OK?G1_PIXELS:0;
}
g1s_result g1s_init(g1_service *s,g1s_lock guard,const g1_backend *backend,void *backend_ctx){
 if(!s||!guard.lock||!guard.unlock||!backend)return G1S_INVALID;
 memset(s,0,sizeof *s);s->guard=guard;s->backend=backend;s->backend_ctx=backend_ctx;s->result=G1_STATE;
 return G1S_OK;
}
g1s_result g1s_connect(g1_service *s,uint64_t *session){
 if(!s||!session)return G1S_INVALID;
 lock(s);g1s_result r=G1S_BUSY;
 if(s->stopping)r=G1S_STOPPING;
 else if(!s->session&&s->state==G1S_IDLE&&s->next_session!=UINT64_MAX){
  s->session=++s->next_session;*session=s->session;r=G1S_OK;
 }
 unlock(s);return r;
}
g1s_result g1s_disconnect(g1_service *s,uint64_t session){
 if(!s)return G1S_INVALID;
 lock(s);
 if(!owner(s,session)){unlock(s);return G1S_SESSION;}
 s->session=0;
 /* In-flight and quarantined jobs survive the client. Never touch
  * worker-owned input, output, or DMA allocations here. */
 if(s->state==G1S_QUEUED||s->state==G1S_COMPLETE)clear_job(s);
 unlock(s);return G1S_OK;
}
g1s_result g1s_submit(g1_service *s,uint64_t session,const void *input,size_t bytes,uint64_t timeout,uint64_t *job){
 if(!s||!input||!bytes||bytes>G1S_INPUT_CAP||!timeout||timeout>G1S_TIMEOUT_MAX||!job)return G1S_INVALID;
 lock(s);g1s_result r=G1S_BUSY;
 if(!owner(s,session))r=G1S_SESSION;
 else if(s->stopping)r=G1S_STOPPING;
 else if(s->state==G1S_IDLE&&s->next_job!=UINT64_MAX){
  memcpy(s->input,input,bytes);s->input_bytes=bytes;s->timeout_us=timeout;
  s->job=++s->next_job;*job=s->job;s->result=G1_STATE;s->state=G1S_QUEUED;r=G1S_OK;
 }
 unlock(s);return r;
}
g1s_result g1s_query(g1_service *s,uint64_t session,uint64_t job,g1s_report *out){
 if(!s||!out)return G1S_INVALID;
 lock(s);g1s_result r=G1S_OK;
 if(!owner(s,session))r=G1S_SESSION;
 else if(!same_job(s,job))r=G1S_JOB;
 else report(s,out);
 unlock(s);return r;
}
g1s_result g1s_collect(g1_service *s,uint64_t session,uint64_t job,void *output,size_t capacity,g1s_report *out){
 if(!s||!out)return G1S_INVALID;
 lock(s);g1s_result r=G1S_OK;
 if(!owner(s,session))r=G1S_SESSION;
 else if(!same_job(s,job))r=G1S_JOB;
 else if(s->state!=G1S_COMPLETE)r=G1S_NOT_READY;
 else if(s->result==G1_OK&&(!output||capacity<G1_PIXELS))r=G1S_INVALID;
 else{
  report(s,out);if(out->bytes)memcpy(output,s->output,out->bytes);
  clear_job(s);
 }
 unlock(s);return r;
}
g1s_result g1s_worker_step(g1_service *s){
 if(!s)return G1S_INVALID;
 lock(s);
 if(s->state!=G1S_QUEUED){unlock(s);return G1S_NOT_READY;}
 s->state=G1S_RUNNING;
 size_t n=s->input_bytes;uint64_t timeout=s->timeout_us;
 unlock(s);
 /* Driver and memory backend belong to the service, not to the session. */
 g1_result r=g1_open(&s->driver,s->backend,s->backend_ctx);
 if(r==G1_OK)r=g1_decode_idr(&s->driver,s->input,n,s->output,sizeof s->output,timeout);
 /* Never discard a quarantined driver. Recovery is an explicit worker action. */
 if(s->driver.state!=G1_CLOSED&&s->driver.state!=G1_QUARANTINED){
  g1_result close=g1_close(&s->driver);
  if(close!=G1_OK)r=close;
 }
 lock(s);
 s->result=r;
 if(s->driver.state!=G1_CLOSED){s->state=G1S_QUARANTINE;s->result=G1_RECOVERY;}
 else if(s->session)s->state=G1S_COMPLETE;
 else clear_job(s);
 unlock(s);return G1S_OK;
}
g1s_result g1s_worker_recover(g1_service *s){
 if(!s)return G1S_INVALID;
 lock(s);
 if(s->state!=G1S_QUARANTINE){unlock(s);return G1S_NOT_READY;}
 s->state=G1S_RECOVERING;unlock(s);
 g1_result r=g1_close(&s->driver);
 lock(s);
 if(r!=G1_OK||s->driver.state!=G1_CLOSED)s->state=G1S_QUARANTINE;
 else if(s->session){s->result=G1_RECOVERY;s->state=G1S_COMPLETE;}
 else clear_job(s);
 unlock(s);return G1S_OK;
}
void g1s_request_stop(g1_service *s){
 if(!s)return;
 lock(s);s->stopping=1;
 /* Shutdown is a drain, not a forced process exit. */
 if(s->state==G1S_QUEUED){
  if(s->session){s->result=G1_STATE;s->state=G1S_COMPLETE;}
  else clear_job(s);
 }
 unlock(s);
}
int g1s_can_stop(g1_service *s){
 if(!s)return 0;
 lock(s);int yes=s->stopping&&!s->session&&s->state==G1S_IDLE;unlock(s);return yes;
}
