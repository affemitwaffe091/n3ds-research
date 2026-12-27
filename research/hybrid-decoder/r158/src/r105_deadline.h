#ifndef R105_DEADLINE_H
#define R105_DEADLINE_H
#include "r104_schedule.h"
typedef struct {unsigned cpu,mvd,deadline;} r105_prediction;
static inline unsigned r105_max(unsigned a,unsigned b){return a>b?a:b;}
static inline unsigned r105_adjust(unsigned n,int bias){
    int v=(int)n+bias;return v<5?5:v>2000?2000:(unsigned)v;
}
static inline int r105_calibrate(int old,int error){
    if(error>240)error=240;
    if(error< -240)error=-240;
    int v=(old*7+error)/8;
    return v>120?120:v< -120?-120:v;
}
static inline r105_prediction r105_predict(unsigned cp,unsigned mp,unsigned cpu_ms,unsigned mvd_ms,
    unsigned meta_ms,unsigned ref_ms,unsigned deadline,int cb,int mb){
    /* Coded-order estimate, not a guarantee: previous queued work and
       reference availability overlap; MVD output has reorder/transfer lag. */
    unsigned c=r105_max(cp*cpu_ms,meta_ms)+cpu_ms;
    c=r105_max(c,ref_ms)+4;
    unsigned m=(mp+1)*mvd_ms+33;
    return (r105_prediction){r105_adjust(c,cb),r105_adjust(m,mb),deadline};
}
static inline int r105_choose(const r101_history *h,int baseline,unsigned cp,unsigned geom,
    r105_prediction p,unsigned future_mvd,int waiting){
    if((h->assisted+1)*20>(h->count+1)*9)return R101_CEILING;
    if(cp>=8)return R104_HARD;
    if(geom>=7)return R104_RELATIVE;
    /* Preserve proven policy when both choices meet the deadline. Prefer
       substantially earlier completion when the next picture risks being late.
       Do not divert more work into a dependent CPU backlog. */
    if(p.cpu+15<p.mvd&&p.mvd>p.deadline&&(!waiting||cp<=2))return R101_ACCEPT;
    if(p.mvd+30<p.cpu&&p.cpu>p.deadline&&cp>=2)return R104_RELATIVE;
    if(baseline==R104_RELATIVE&&cp<=3&&future_mvd>=4&&p.cpu<=p.mvd+15&&!waiting)
        return R101_ACCEPT;
    return baseline;
}
/* A deadline tie-breaker, not a replacement for throughput balancing.
 * Never remove an otherwise accepted target; retain both queue guards.
 * Only permit a narrowly bounded promotion into otherwise spare CPU work. */
static inline int r105_conservative(const r101_history *h,int baseline,unsigned cp,unsigned geom,
    r105_prediction p,unsigned future_mvd,int waiting){
    if((h->assisted+1)*20>(h->count+1)*9)return R101_CEILING;
    if(cp>=8)return R104_HARD;
    if(geom>=7)return R104_RELATIVE;
    if(baseline==R101_ACCEPT)return baseline;
    if(baseline!=R104_RELATIVE&&baseline!=R101_BALANCE)return baseline;
    if(waiting||cp>3)return baseline;
    if(p.cpu+15<p.mvd&&p.mvd>p.deadline)return R101_ACCEPT;
    if(future_mvd>=4&&cp<=2&&p.cpu<=p.mvd+15&&p.mvd>p.deadline)return R101_ACCEPT;
    return baseline;
}
/* Only remove an already accepted CPU job. Limit extra hardware work
 * while previous diversions are still visible in the rolling history. */
static inline int r112_divert(unsigned policy,int reason,int clock_valid,
    unsigned cp,unsigned ready,r105_prediction p,unsigned since){
    if((policy!=5&&policy!=6)||reason!=R101_ACCEPT||!clock_valid)return 0;
    unsigned gap=policy==5?48:20;
    unsigned late=policy==5?85:55;
    return since>=gap&&cp>=3&&ready<8&&p.cpu>p.deadline+late&&
        p.mvd+60<p.cpu&&p.mvd<=p.deadline+15;
}
#endif
