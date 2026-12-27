#ifndef ANI_MVD_BUDGET_H
#define ANI_MVD_BUDGET_H
#include <stdint.h>
/* Level limits in macroblocks. Unknown levels reserve the full AVC DPB. */
static inline unsigned mvd_refs(unsigned mbs,int level)
{
    unsigned lim=level<=0?0:level<=30?8100:level==31?18000:level==32?20480:
                 level==40||level==41?32768:level==42?34816:level==50?110400:0;
    unsigned n=lim&&mbs?lim/mbs:16;
    return n>16?16:n?n:1;
}
static inline uint32_t mvd_bytes(unsigned mbs,unsigned refs)
{
    return (448u*mbs+32u)*(refs+1u)+0x2000u;
}
#endif
