#ifndef ANI_R138_RECEIPT_H
#define ANI_R138_RECEIPT_H
#include <stdint.h>
#include <string.h>
/* QA-only bounded, explicitly versioned wire record of actual owners'
 * final counters. No scheduling, allocation, I/O or waiting here. */
enum {R138_MAX_HOLDS=256,R138_MAGIC=0x38333152};
typedef struct {uint32_t wall_ms,media_ms,kind,duration_ms;} r138_hold;
typedef struct {uint32_t request,actual,geometry,vram;} r138_capacity;
typedef struct {uint32_t cap,used,peak,acquire,release,recycle,exhaust,bad,teardown;} r138_pool;
typedef struct {
    uint32_t shown,emitted,skipped,decoder_skips,intentional,reset_drops,resets,
        holds,hold_ms,audio_errors,dsp_frames,dsp_fallbacks,mvd_shown,pred_shown,mvd_dropped,pred_dropped;
} r138_player;
typedef struct {
    uint32_t magic,version,mode,complete,planned_count,planned_ms,planned_shown,
        planned_ok,capacity_count,pool_count,player_count,n,lost;
    r138_capacity capacity;
    r138_pool pool;
    r138_player player;
    r138_hold events[R138_MAX_HOLDS];
} r138_receipt;
_Static_assert(sizeof(r138_hold)==16,"r138 hold schema");
_Static_assert(sizeof(r138_capacity)==16,"r138 capacity schema");
_Static_assert(sizeof(r138_pool)==36,"r138 pool schema");
_Static_assert(sizeof(r138_player)==64,"r138 player schema");
_Static_assert(sizeof(r138_receipt)==168+16*R138_MAX_HOLDS,"r138 receipt schema");
static inline void r138_reset(r138_receipt *r,unsigned mode){
    memset(r,0,sizeof *r);r->magic=R138_MAGIC;r->version=1;r->mode=mode;
}
static inline void r138_record(r138_receipt *r,r138_hold h){
    if(r->n==R138_MAX_HOLDS){if(r->lost!=UINT32_MAX)r->lost++;return;}
    r->events[r->n++]=h;
}
/* Final physical acceptance: same sampled event durations as actual player
 * accounting, exact capacities and cleanup, chosen owned 32s clip only. */
static inline int r138_valid_for(const r138_receipt *r,unsigned shown,unsigned low_ms,unsigned high_ms){
    if(!r||r->magic!=R138_MAGIC||r->version!=1||(r->mode!=0&&r->mode!=2)||
       r->complete!=1||r->planned_count!=1||r->planned_ok!=1||
       r->planned_ms<low_ms||r->planned_ms>high_ms||r->planned_shown!=shown||
       r->capacity_count!=1||r->pool_count!=1||r->player_count!=1||r->lost||
       r->n>R138_MAX_HOLDS)return 0;
    const r138_capacity *c=&r->capacity;
    const r138_pool *p=&r->pool;
    const r138_player *v=&r->player;
    if(c->request!=48||c->actual!=48||c->geometry!=16||c->vram!=8||
       p->cap!=28||p->used||!p->peak||p->peak>p->cap||!p->acquire||
       p->acquire!=p->release||p->recycle>p->acquire||p->teardown>p->release||p->exhaust||p->bad||
       v->shown!=r->planned_shown||v->emitted<v->shown||v->skipped||v->decoder_skips||
       v->intentional||v->reset_drops||v->resets||v->audio_errors||!v->dsp_frames||v->dsp_fallbacks||
       (uint64_t)v->mvd_shown+v->pred_shown!=v->shown||v->mvd_dropped||v->pred_dropped)return 0;
    unsigned open=0,count=0;uint32_t start=0,prev=0;uint64_t sum=0;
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
    return !open&&count==v->holds&&sum==v->hold_ms;
}
static inline int r138_valid(const r138_receipt *r){return r138_valid_for(r,960,31900,32500);}
#endif
