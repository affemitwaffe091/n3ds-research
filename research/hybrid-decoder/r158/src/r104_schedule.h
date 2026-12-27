#ifndef R104_SCHEDULE_H
#define R104_SCHEDULE_H
#include "r101_schedule.h"
enum { R104_HARD=2,R104_RELATIVE=4 };
static inline unsigned r111_adapt(unsigned cpu,unsigned mvd){
    uint64_t sum=(uint64_t)cpu+mvd;
    if(!sum)return 450;
    unsigned cap=(1000ull*mvd+sum/2)/sum;
    return cap<350?350:cap>500?500:cap;
}
static inline int r104_choose_limit(const r101_history *h,unsigned cp,unsigned mp,unsigned cpu,unsigned mvd,
    unsigned hard,unsigned future_mvd,unsigned ready,int slope,int waiting,int predictive,unsigned cap){
    if((h->assisted+1)*1000>(h->count+1)*cap)return R101_CEILING;
    if(cp>=hard)return R104_HARD;
    /* Do not treat metadata stalls as identical to active CPU compute.
       Relax relative backlog only with bounded, discovered hardware work. */
    unsigned extra=predictive?(future_mvd>6?6:future_mvd):0;
    if(predictive&&ready<4&&slope<0&&!waiting)extra=0;
    if(cp>=3&&cp>mp+2+extra)return R104_RELATIVE;
    uint64_t c=(uint64_t)(h->assisted+1)*cpu;
    uint64_t m=(uint64_t)(h->count-h->assisted+1)*mvd;
    if(predictive&&future_mvd&&cp<hard/2)m+=(uint64_t)(future_mvd>4?4:future_mvd)*mvd/2;
    return c<=m+mvd?R101_ACCEPT:R101_BALANCE;
}
static inline int r104_choose(const r101_history *h,unsigned cp,unsigned mp,unsigned cpu,unsigned mvd,
    unsigned hard,unsigned future_mvd,unsigned ready,int slope,int waiting,int predictive){
    return r104_choose_limit(h,cp,mp,cpu,mvd,hard,future_mvd,ready,slope,waiting,predictive,450);
}
#endif
