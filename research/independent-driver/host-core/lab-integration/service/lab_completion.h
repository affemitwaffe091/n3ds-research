#ifndef LAB_COMPLETION_H
#define LAB_COMPLETION_H
#include <stdint.h>
typedef enum { LC_IDLE,LC_ACTIVE,LC_OBSERVED,LC_SAFE,LC_QUARANTINE,LC_NORMAL } lc_state;
typedef struct { lc_state state;uint32_t sequence,last_status; } lab_completion;
/* Classification and state bookkeeping only; no MMIO or DMA authority. */
int lc_start(lab_completion*c,uint32_t sequence);
int lc_sample(lab_completion*c,uint32_t sequence,uint32_t status,int timed_out);
int lc_ack_and_fence(lab_completion*c,uint32_t ack_status,int (*fence)(void*),void*ctx);
int lc_recover(lab_completion*c,int (*fence)(void*),void*ctx);
int lc_releasable(const lab_completion*c);
#endif
