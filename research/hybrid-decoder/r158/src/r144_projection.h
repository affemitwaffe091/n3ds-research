#ifndef ANI3DS_R144_PROJECTION_H
#define ANI3DS_R144_PROJECTION_H
#include <stdint.h>
/* Only explicit matched native local replay. 0 inactive, 1 stock, 2 trial. */
extern int r144_arm;
extern int r148_native;
extern int r149_enabled,r149_probe,r150_discard_exact,r151_collect,r151_enabled,r152_reuse_exact;
enum {R150_PICTURES=2880};
int r150_lab_start(void);
void r150_lab_stop(void);
int r149_probe_prepare(int arm);
int r149_probe_export(int complete);
void r149_probe_note(unsigned refs,unsigned targets);
extern int r146_online;
int r144_prepare(int arm);
int r144_export(int complete);
void r144_projection_note(int64_t pts,int poc,unsigned frame_num,unsigned slot,
    uint32_t hash,unsigned avoided,uint64_t ticks);
#endif
