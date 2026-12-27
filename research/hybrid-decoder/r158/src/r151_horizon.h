#ifndef ANI_R151_HORIZON_H
#define ANI_R151_HORIZON_H
#include <stdint.h>
enum {R151_HORIZON=20};
typedef struct {unsigned cpu,mvd,cpu_when_mvd;} r151_job;
typedef struct {
    unsigned cp,mp,geom,ready,capacity,waiting,geometry_waiting,texture_full;
    int slope;
    unsigned clock_valid,deadline,current_cpu_ready,current_mvd_ready,since_swap;
    unsigned current_cpu,current_mvd,current_cpu_when_mvd,pending_cpu,pending_mvd,future_mandatory_cpu,future_mandatory_mvd;
    unsigned future_n,optional_n;
    r151_job optional[R151_HORIZON];
} r151_input;
enum {R151_KEEP,R151_PROMOTE,R151_DIVERT,R151_GUARD,R151_NO_PRESSURE,R151_DEADLINE,R151_HORIZON_COST};
typedef struct {uint64_t best_cpu,best_mvd,media;unsigned reason;} r151_result;
static inline uint64_t r151_max(uint64_t a,uint64_t b){return a>b?a:b;}
static inline uint64_t r151_best(const r151_input *p,unsigned use_cpu){
    r151_job q[R151_HORIZON];uint64_t optional_mvd=0,optional_base=0;
    for(unsigned i=0;i<p->optional_n;i++){
        r151_job v=p->optional[i];optional_mvd+=v.mvd;optional_base+=v.cpu_when_mvd;
        unsigned j=i;
        /* Ascending relative CPU service cost, bounded 20 candidates; try
         * every prefix split of model work, not a fixed CPU fraction. */
        while(j&&((int64_t)v.cpu-v.cpu_when_mvd)*q[j-1].mvd<((int64_t)q[j-1].cpu-q[j-1].cpu_when_mvd)*v.mvd){q[j]=q[j-1];j--;}
        q[j]=v;
    }
    uint64_t c=(uint64_t)p->pending_cpu+p->future_mandatory_cpu+optional_base+(use_cpu?p->current_cpu:p->current_cpu_when_mvd);
    uint64_t m=(uint64_t)p->pending_mvd+p->future_mandatory_mvd+optional_mvd+(use_cpu?0:p->current_mvd);
    uint64_t best=r151_max(c,m);
    for(unsigned i=0;i<p->optional_n;i++){
        c=c-q[i].cpu_when_mvd+q[i].cpu;m-=q[i].mvd;uint64_t v=r151_max(c,m);if(v<best)best=v;
    }
    return best;
}
/* Only add new exact reference syntax work when known CPU/MVD
 * makespan permits. Existing exact references carry no new cost. */
static inline int r151_exact_allow(const r151_input *p,unsigned added_us){
    if(!added_us||p->future_n>R151_HORIZON||p->optional_n>p->future_n)return 1;
    if(added_us>R151_HORIZON*250000u||p->future_mandatory_cpu>UINT32_MAX-added_us)return 0;
    r151_input q=*p;q.future_mandatory_cpu+=added_us;
    return r151_best(&q,1)<=r151_best(p,0)+12000ull;
}
static inline r151_result r151_choose(const r151_input *p,int baseline,int accept,int ceiling,int balance,int relative,int allow_divert){
    r151_result r={0};
    if(p->future_n>R151_HORIZON||p->optional_n>p->future_n||p->capacity<8||p->ready>p->capacity||
       !p->current_cpu||!p->current_mvd)return r;
    r.media=(uint64_t)(p->future_n+1)*33333;
    r.best_cpu=r151_best(p,1);r.best_mvd=r151_best(p,0);
    if(baseline==accept){
        if(!allow_divert||!p->clock_valid||p->since_swap<48||p->ready>=8||p->cp<3||p->mp>2||
           p->texture_full||p->geometry_waiting||
           (uint64_t)p->pending_mvd+p->future_mandatory_mvd+33333>=r.media||
           (uint64_t)p->current_cpu_ready<=p->deadline+55000ull||
           (uint64_t)p->current_mvd_ready+15000ull>p->deadline||
           r.best_mvd+20000ull>=r.best_cpu)return r;
        /* Do not repeat the aggressive deadline-only diversion. Require
         * known future cheaper CPU work and genuinely spare MVD horizon. */
        int alternate=0;
        for(unsigned i=0;i<p->optional_n;i++)
            if((uint64_t)p->optional[i].cpu+20000ull<p->current_cpu)alternate=1;
        if(alternate)r.reason=R151_DIVERT;
        return r;
    }
    if(baseline!=ceiling&&baseline!=balance&&baseline!=relative)return r;
    if(p->cp>2||p->geom>=6||p->waiting||p->geometry_waiting||p->texture_full){
        r.reason=R151_GUARD;return r;
    }
    if(p->future_n<4||p->ready>=p->capacity-4||
       ((uint64_t)p->future_mandatory_mvd+p->pending_mvd<=r.media&&p->slope>=0&&p->ready>=8)){
        r.reason=R151_NO_PRESSURE;return r;
    }
    if(!p->clock_valid||(uint64_t)p->current_cpu_ready+12000>=p->current_mvd_ready||
       (p->ready<4&&(uint64_t)p->current_cpu_ready>p->deadline+33333ull)){
        r.reason=R151_DEADLINE;return r;
    }
    if(r.best_cpu>r.best_mvd+12000ull||r.best_cpu>r.media+(uint64_t)p->ready*33333){
        r.reason=R151_HORIZON_COST;return r;
    }
    r.reason=R151_PROMOTE;return r;
}
#endif
