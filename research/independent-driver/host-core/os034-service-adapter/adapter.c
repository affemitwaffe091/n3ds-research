
#include "adapter.h"
#include <string.h>
_Static_assert(G1_PIXELS%W_BLOCK==0,"whole output blocks");
static void clear(g1_wire *w){
 memset(w->input,0,sizeof w->input);
 memset(w->output,0,sizeof w->output);
 w->used=0;w->ready=0;w->job=0;
}
g1s_result wire_connect(g1_wire *w,g1_service *s){
 if(!w||!s||w->session)return G1S_INVALID;
 uint64_t token=0;g1s_result r=g1s_connect(s,&token);
 if(r==G1S_OK){memset(w,0,sizeof *w);w->core=s;w->session=token;}
 return r;
}
g1s_result wire_disconnect(g1_wire *w){
 if(!w||!w->session)return G1S_INVALID;
 g1s_result r=g1s_disconnect(w->core,w->session);
 if(r==G1S_OK){clear(w);w->session=0;w->core=NULL;}
 return r;
}
void wire_dispatch(g1_wire *w,uint32_t p[W_CAP_WORDS]){
 unsigned h=p[0],id=h>>16,extra=0;g1s_result r=G1S_INVALID;
 if(!w||!w->session)r=G1S_SESSION;
 else if(h==W_MSG(W_HELLO,0)){p[2]=W_VERSION;p[3]=0;extra=2;r=G1S_OK;}
 else if(h==W_MSG(W_RESET,0)){if(w->job)r=G1S_BUSY;else{clear(w);r=G1S_OK;}}
 else if(id==W_PUSH&&!w->job&&!w->ready){
  unsigned n=p[2];
  if(n&&n<=W_BLOCK&&h==W_MSG(W_PUSH,2+(n+3)/4)&&p[1]==w->used&&n<=W_FRAME-w->used){
   memcpy(w->input+w->used,p+3,n);w->used+=n;r=G1S_OK;
  }
 }else if(h==W_MSG(W_SUBMIT,0)&&w->used==W_FRAME&&!w->job&&!w->ready){
  r=g1s_submit(w->core,w->session,w->input,w->used,1000000,&w->job);
  if(r==G1S_OK){memset(w->input,0,sizeof w->input);w->used=0;}
 }else if(h==W_MSG(W_POLL,0)&&w->job){
  g1s_report report;
  r=g1s_query(w->core,w->session,w->job,&report);
  if(r==G1S_OK){
   if(report.state==G1S_COMPLETE){
    r=g1s_collect(w->core,w->session,w->job,w->output,sizeof w->output,&report);
    if(r==G1S_OK){w->job=0;w->ready=report.result==G1_OK&&report.bytes==sizeof w->output;}
   }
   if(r==G1S_OK){p[2]=report.state;p[3]=(uint32_t)report.result;p[4]=w->ready?G1_PIXELS:0;extra=3;}
  }
 }else if(h==W_MSG(W_FETCH,1)&&w->ready&&p[1]<=G1_PIXELS-W_BLOCK&&p[1]%W_BLOCK==0){
  unsigned off=p[1];memcpy(p+2,w->output+off,W_BLOCK);extra=W_BLOCK/4;r=G1S_OK;
 }
 p[0]=W_MSG(id,1+extra);p[1]=(uint32_t)r;
}
