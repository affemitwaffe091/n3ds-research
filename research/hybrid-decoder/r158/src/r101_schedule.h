#ifndef R101_SCHEDULE_H
#define R101_SCHEDULE_H
#include <stdint.h>
enum { R101_WINDOW=48, R101_ACCEPT=0,R101_CEILING=1,R101_BACKLOG=2,R101_BALANCE=3 };
typedef struct { unsigned count,head,assisted; uint8_t hist[R101_WINDOW]; } r101_history;
static inline void r101_expire(r101_history *h){
    if(h->count==R101_WINDOW){h->assisted-=h->hist[h->head];h->count--;}
}
static inline void r101_record(r101_history *h,unsigned assisted){
    h->hist[h->head]=!!assisted;h->head=(h->head+1)%R101_WINDOW;h->count++;h->assisted+=!!assisted;
}
static inline int r101_choose(const r101_history *h,unsigned cpu_pending,unsigned mvd_pending,unsigned cpu_us,unsigned mvd_us){
    if((h->assisted+1)*20>(h->count+1)*9)return R101_CEILING;
    if(cpu_pending>=8||(cpu_pending>=3&&cpu_pending>mvd_pending+2))return R101_BACKLOG;
    uint64_t cpu=(uint64_t)(h->assisted+1)*cpu_us;
    uint64_t mvd=(uint64_t)(h->count-h->assisted+1)*mvd_us;
    return cpu<=mvd+mvd_us?R101_ACCEPT:R101_BALANCE;
}
#endif
