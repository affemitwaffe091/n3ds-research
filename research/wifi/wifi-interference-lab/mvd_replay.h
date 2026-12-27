#ifndef MVD_REPLAY_H
#define MVD_REPLAY_H
#include <stdint.h>
#include <stdbool.h>
#define MVD_PICTURES 180
typedef struct {uint32_t frames,hash,err;uint64_t ticks,pop,wall,start,end,au[MVD_PICTURES],copy_ticks,flush_ticks,readback_ticks,output_ticks,info_ticks;uint32_t calls,info_calls;uint32_t hashes[MVD_PICTURES];uint64_t au_begin[MVD_PICTURES],au_end[MVD_PICTURES],out_tick[MVD_PICTURES],input_wait;uint32_t input_stalls,consumed[MVD_PICTURES],frontier[MVD_PICTURES];} MvdResult;
extern uint32_t mvd_ipc_active,mvd_current_au;
extern bool mvd_probe_info;
extern uint8_t *video_input;
extern uint32_t video_frontier,video_consumed,video_failed,video_next_size;
#define VIDEO_SIZE 5919344u
#define VIDEO_SEED 1572864u
bool mvd_replay(MvdResult *r,void (*begin)(void),void (*finish)(void));
void mvd_replay_free(void);
#endif
