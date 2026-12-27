#ifndef MVD_REPLAY_H
#define MVD_REPLAY_H
#include <stdint.h>
#include <stdbool.h>
#define MVD_PICTURES 180
typedef struct {uint32_t frames,hash,err;uint64_t ticks,pop,wall,start,end,au[MVD_PICTURES];uint32_t hashes[MVD_PICTURES];} MvdResult;
extern uint32_t mvd_ipc_active;
bool mvd_replay(MvdResult *r,void (*begin)(void),void (*finish)(void));
void mvd_replay_free(void);
#endif
