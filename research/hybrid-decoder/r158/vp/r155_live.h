#ifndef ANI_R155_LIVE_H
#define ANI_R155_LIVE_H
#include "r138_receipt.h"
#include <stdint.h>
enum {R155_MAGIC=0x35353152,R155_VERSION=1,R155_MODE_COMBINED=15};
typedef struct {
    uint32_t magic,version,header_bytes,mode_flags,attempts,natural_eof,finalized;
    int32_t return_code;
    uint32_t start_ms,duration_ms,last_ms,width,height,fps_num,fps_den,source_frames,
        hybrid,reader_eof,decoder_done,audio_done;
    int32_t reader_error;
    uint32_t render_fail,fatal,audio_rate,pauses,seeks,lid_closes,rebuffer_events,
        heap_min_kib,heap_samples,av_samples;
    int32_t av_min_ms,av_max_ms;
    uint32_t aac,network_media;
} r155_live_meta;
_Static_assert(sizeof(r155_live_meta)==140,"r155 wire metadata");
static inline int r155_accounted(const r155_live_meta *m,const r138_receipt *r){
    if(!m||!r||m->magic!=R155_MAGIC||m->version!=R155_VERSION||
       m->header_bytes!=sizeof *m||m->finalized!=1||m->attempts!=1||
       r->magic!=R138_MAGIC||r->version!=1||r->mode!=2||r->complete!=1||
       r->planned_count||r->planned_ms||r->planned_shown||r->planned_ok||
       r->capacity_count!=1||r->pool_count!=1||r->player_count!=1||
       r->lost||r->n>R138_MAX_HOLDS)return 0;
    unsigned open=0,count=0;
    uint32_t start=0,prev=0;
    uint64_t sum=0;
    for(unsigned i=0;i<r->n;i++){
        const r138_hold *h=&r->events[i];
        if((i&&h->wall_ms<prev)||h->kind>2||(h->kind==2&&i!=r->n-1))return 0;
        prev=h->wall_ms;
        if(h->kind==1){
            if(open||h->duration_ms)return 0;
            open=1;start=h->wall_ms;count++;
        }else{
            if(!open||h->duration_ms!=h->wall_ms-start)return 0;
            open=0;sum+=h->duration_ms;
        }
    }
    return !open&&count==r->player.holds&&sum==r->player.hold_ms;
}
/* This checks terminal accounting, not an external video/audio quality oracle.
 * Source frame count is optional in HLS; natural EOF + all emitted frames
 * shown is required regardless. A raw log must separately confirm stream
 * identity, no provider retry and measured A/V behavior. */
static inline int r155_full(const r155_live_meta *m,const r138_receipt *r){
    if(!r155_accounted(m,r)||m->return_code||m->mode_flags!=R155_MODE_COMBINED||
       m->natural_eof!=1||m->start_ms||!m->duration_ms||!m->last_ms||
       (uint64_t)m->last_ms+2000<m->duration_ms||
       (uint64_t)m->duration_ms+2000<m->last_ms||
       m->width!=1920||m->height!=1080||!m->fps_den||
       (uint64_t)m->fps_num!=30ULL*m->fps_den||
       m->hybrid!=1||m->network_media!=1||m->reader_eof!=1||m->decoder_done!=1||m->audio_done!=1||
       m->reader_error||m->render_fail||m->fatal||!m->audio_rate||m->aac!=1||
       m->pauses||m->seeks||m->lid_closes||!m->heap_min_kib||!m->heap_samples||
       !m->av_samples||m->av_min_ms>m->av_max_ms)return 0;
    const r138_capacity *c=&r->capacity;
    const r138_pool *p=&r->pool;
    const r138_player *v=&r->player;
    if(c->request!=48||c->actual!=48||c->geometry!=16||c->vram!=8||
       p->cap!=28||p->used||!p->peak||p->peak>p->cap||!p->acquire||
       p->acquire!=p->release||p->recycle>p->acquire||p->teardown>p->release||
       p->exhaust||p->bad||!v->shown||v->emitted!=v->shown||
       (m->source_frames&&m->source_frames!=v->shown)||
       v->skipped||v->decoder_skips||v->intentional||v->reset_drops||v->resets||
       v->audio_errors||!v->dsp_frames||v->dsp_fallbacks||
       (uint64_t)v->mvd_shown+v->pred_shown!=v->shown||
       v->mvd_dropped||v->pred_dropped)return 0;
    return 1;
}
static inline int r155_zero(const r155_live_meta *m,const r138_receipt *r){
    return r155_full(m,r)&&!m->rebuffer_events&&!r->player.holds&&!r->player.hold_ms;
}
#endif
