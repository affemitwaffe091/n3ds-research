#ifndef R99_SCHEDULE_H
#define R99_SCHEDULE_H
#include <stdint.h>
/* Cost in microseconds, bounded EWMA. Assignment is immutable once published.
 * Estimate cumulative engine demand, not merely observed wait time. */
static inline unsigned r99_ewma(unsigned old,unsigned sample,unsigned lo,unsigned hi){
    if(sample<lo)sample=lo;
    if(sample>hi)sample=hi;
    return (old*7+sample+4)/8;
}
static inline int r99_choose(unsigned seq,unsigned targets,unsigned done,
                             unsigned mvd_done,unsigned cpu_us,unsigned mvd_us){
    /* Cumulative 45% ceiling. A short backlog guard prevents the CPU
     * falling arbitrarily far behind the bounded producer lookahead.
     * Permit at least two outstanding jobs even when MVD is blocked. */
    if((uint64_t)(targets+1)*20>(uint64_t)(seq+1)*9)return 0;
    unsigned cpu_pending=targets>done?targets-done:0;
    unsigned mvd_assigned=seq-targets;
    unsigned mvd_pending=mvd_assigned>mvd_done?mvd_assigned-mvd_done:0;
    if(cpu_pending>=8)return 0;
    uint64_t cpu=(uint64_t)(targets+1)*cpu_us;
    uint64_t mvd=(uint64_t)(mvd_assigned+1)*mvd_us;
    /* Compare projected total work, with small bounded backlog feedback.
     * CPU metadata waits do not count as CPU computation. */
    if(cpu_pending>=3&&cpu_pending>mvd_pending+2)return 0;
    return cpu<=mvd+(uint64_t)mvd_us;
}
#endif
