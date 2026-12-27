#ifndef ANI_MVD_PACKET_LIMIT_H
#define ANI_MVD_PACKET_LIMIT_H
#include <stddef.h>
#define MVD_COLD_LIMIT (384u*1024u)
#define MVD_WARM_LIMIT (512u*1024u)
/* First picture may require 522208 bytes of additional private MVD heap
 * during DPB initialization. Warm allowance is restricted to fixed,
 * validated SPS/PPS, compact progressive SW5, after actual picture decode.
 * Reset/seek must clear warmed state. Never apply to unknown configurations. */
static inline size_t mvd_packet_limit(int compact,int sw5,int warm)
{
    return compact&&sw5&&warm?MVD_WARM_LIMIT:MVD_COLD_LIMIT;
}
#endif
