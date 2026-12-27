#ifndef ANI3DS_R143_PROJECTION_H
#define ANI3DS_R143_PROJECTION_H
#include <stdint.h>
#define R143_PAIRS 8
typedef struct {
    unsigned frame,slot,reverse,stock_ok,trial_ok,mismatch;
    uint32_t stock_digest,trial_digest;
    uint64_t stock_ticks,trial_ticks,tail_ticks,stock_avoided,trial_avoided;
} r143_row;
extern int r143_probe;
extern unsigned r143_count,r143_bad;
extern r143_row r143_rows[R143_PAIRS];
void r143_reset_measurements(void);
#endif
