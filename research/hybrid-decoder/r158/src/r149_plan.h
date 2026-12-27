#ifndef ANI_R149_PLAN_H
#define ANI_R149_PLAN_H
#include <stdint.h>
/* Selective exact-metadata dependency closure, before commitment. No
 * allocator, no MVD raw metadata guess, no mutation of an already committed
 * AU's disposition, and no wait on a future hardware pop. */
enum { R149_NONE, R149_ROOT, R149_BREF };
enum { R149_READY, R149_LATE, R149_UNSUPPORTED, R149_CHAIN, R149_BUDGET };
enum { R149_CHAIN_MAX=8, R149_PENDING_MAX=5 };
typedef struct {
    unsigned serial;
    int16_t col;
    uint8_t kind, exact;
} r149_node;
static inline unsigned r149_preview(const r149_node *n,unsigned count,int col,unsigned target_serial,
    unsigned committed,unsigned pending,unsigned chain[R149_CHAIN_MAX],unsigned *added){
    unsigned k=0,limit=target_serial;
    *added=0;
    for(;;){
        if(col<0||(unsigned)col>=count)return R149_UNSUPPORTED;
        const r149_node *r=&n[col];
        if(!r->serial||r->serial>=limit||(r->kind!=R149_ROOT&&r->kind!=R149_BREF))return R149_UNSUPPORTED;
        if(r->exact)break;
        if(r->serial<=committed)return R149_LATE;
        if(k==R149_CHAIN_MAX)return R149_CHAIN;
        if(pending>=R149_PENDING_MAX||k>=R149_PENDING_MAX-pending)return R149_BUDGET;
        chain[k++]=(unsigned)col;
        if(r->kind==R149_ROOT)break;
        limit=r->serial;col=r->col;
    }
    *added=k;return R149_READY;
}
static inline unsigned r149_request(r149_node *n,unsigned count,int col,unsigned target_serial,
    unsigned committed,unsigned pending,unsigned *added){
    unsigned chain[R149_CHAIN_MAX]={0};
    unsigned why=r149_preview(n,count,col,target_serial,committed,pending,chain,added);
    if(why!=R149_READY)return why;
    /* Atomicity with respect to the single planner: only after the entire
     * closure validates. Existing exact earlier references need no new slot. */
    for(unsigned i=0;i<*added;i++)n[chain[i]].exact=1;
    return R149_READY;
}
#endif
