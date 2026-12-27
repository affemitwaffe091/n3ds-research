#ifndef ANI3DS_PACKET_BUDGET_H
#define ANI3DS_PACKET_BUDGET_H
#include <stddef.h>
#define VP_MIB ((size_t)1024*1024)
#define VP_MEM_RESERVE (16*VP_MIB) /* v0.4.0 target reserve */
#define VP_HYBRID_RESERVE (38*VP_MIB)
/* Historical snapshot peak: 21*510 KiB = 10.46 MiB.
 * Credit only 10 MiB of the old reserve, and only when a dedicated
 * 24/28-block pool has actually been allocated BEFORE budgeting. */
static inline size_t vp_hybrid_reserve(unsigned metadata_blocks)
{
    return metadata_blocks>=24?28*VP_MIB:VP_HYBRID_RESERVE;
}
#define VP_AHEAD_MAX (48*VP_MIB)
#define VP_PAST_MAX (16*VP_MIB)
#define VP_AHEAD_PACKETS 16000
#define VP_PAST_PACKETS 4000
typedef struct { size_t ahead,past; } vp_packet_budget;
static inline vp_packet_budget vp_packet_budget_for(size_t free_bytes)
{
    size_t available=free_bytes>VP_MEM_RESERVE?free_bytes-VP_MEM_RESERVE:0;
    size_t ahead=available/4*3,past=available/4;
    return (vp_packet_budget){ahead>VP_AHEAD_MAX?VP_AHEAD_MAX:ahead,
                              past>VP_PAST_MAX?VP_PAST_MAX:past};
}
/* Optional cache is first to go. Hysteresis prevents churn around threshold. */
static inline int vp_memory_pressure(int previous,size_t free_bytes)
{
    return free_bytes<(previous?16:12)*VP_MIB;
}
/* Do not let a missing audio track defeat the byte/packet ceilings.
 * Permit a small bounded spill only when audio needs more packets. */
static inline int vp_reader_wait(size_t bytes,int packets,int audio_needed,
                                 size_t soft_limit,int pressure)
{
    if(packets>=VP_AHEAD_PACKETS)return 1;
    if(pressure && bytes>=VP_MIB)return 1;
    if(bytes<soft_limit)return 0;
    return !audio_needed || bytes-soft_limit>=2*VP_MIB;
}
/* Local 1080p reliability trial. The top chunk plus unused heap range
 * is only a conservative growth proxy, NOT the largest free bin.
 * Keep enough input for ordinary GOPs and audio; never expand a budget. */
#define R131D_NORMAL_AHEAD (16*VP_MIB)
#define R131D_TIGHT_AHEAD (10*VP_MIB)
#define R131D_REOPEN_AHEAD (8*VP_MIB)
static inline size_t r131d_limit(size_t normal,size_t ceiling){
    return normal<ceiling?normal:ceiling;
}
static inline int r131d_near_limit(size_t free_bytes,size_t room,size_t top,int known){
    return known&&free_bytes<26*VP_MIB&&room<512*1024&&top<512*1024-room;
}
/* Online allocations include TLS and receiver state. Start draining
 * earlier than the local-only 512 KiB threshold. */
static inline int r131f_near_limit(size_t free_bytes,size_t room,size_t top,int known){
    return known&&free_bytes<26*VP_MIB&&room<2*VP_MIB&&top<2*VP_MIB-room;
}
#endif
