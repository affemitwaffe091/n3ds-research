#ifndef ANI_R151_COST_H
#define ANI_R151_COST_H
#include <stdint.h>
enum {R151_CPU_SPATIAL,R151_CPU_EXACT,R151_MVD_REF,R151_MVD_DISP,R151_EXACT_REF,R151_CPU_OTHER,R151_CLASSES};
enum {R151_BINS=5,R151_MIN_SAMPLES=8};
/* One writer per class (CPU target/ref or MVD). Publish one coherent
 * count/cost word; planner reads acquire without a lock or torn sample. */
typedef struct {uint32_t count_cost,abs_error;} r151_bucket;
enum {R151_COST_BITS=18,R151_COST_MASK=(1u<<R151_COST_BITS)-1,R151_COUNT_MAX=(1u<<(32-R151_COST_BITS))-1};
static inline unsigned r151_count(const r151_bucket *b){return __atomic_load_n(&b->count_cost,__ATOMIC_ACQUIRE)>>R151_COST_BITS;}
static inline unsigned r151_cost(const r151_bucket *b){return __atomic_load_n(&b->count_cost,__ATOMIC_ACQUIRE)&R151_COST_MASK;}
typedef struct {r151_bucket b[R151_CLASSES][R151_BINS];} r151_tracker;
static inline unsigned r151_bin(unsigned bytes){
    return bytes<4096?0:bytes<12288?1:bytes<32768?2:bytes<98304?3:4;
}
static inline unsigned r151_clip(unsigned x,unsigned lo,unsigned hi){return x<lo?lo:x>hi?hi:x;}
static inline void r151_observe(r151_tracker *t,unsigned kind,unsigned bytes,unsigned us){
    if(kind>=R151_CLASSES||!bytes)return;
    r151_bucket *b=&t->b[kind][r151_bin(bytes)];
    us=r151_clip(us,1000,250000);
    uint32_t v=__atomic_load_n(&b->count_cost,__ATOMIC_RELAXED);
    unsigned n=v>>R151_COST_BITS,prev=v&R151_COST_MASK;
    if(!n){__atomic_store_n(&b->count_cost,(1u<<R151_COST_BITS)|us,__ATOMIC_RELEASE);return;}
    unsigned error=us>prev?us-prev:prev-us;
    unsigned err=__atomic_load_n(&b->abs_error,__ATOMIC_RELAXED);
    __atomic_store_n(&b->abs_error,(err*7+error+4)/8,__ATOMIC_RELAXED);
    unsigned next=(prev*7+us+4)/8;
    if(n<R151_COUNT_MAX)n++;
    __atomic_store_n(&b->count_cost,(n<<R151_COST_BITS)|next,__ATOMIC_RELEASE);
}
static inline unsigned r151_estimate(const r151_tracker *t,unsigned kind,unsigned bytes,unsigned global){
    global=r151_clip(global,1000,250000);
    if(kind>=R151_CLASSES||!bytes)return global;
    const r151_bucket *b=&t->b[kind][r151_bin(bytes)];
    uint32_t v=__atomic_load_n(&b->count_cost,__ATOMIC_ACQUIRE);
    unsigned samples=v>>R151_COST_BITS,us=v&R151_COST_MASK;
    if(samples<R151_MIN_SAMPLES)return global;
    /* Sparse class/size estimates start from global and gain trust through
     * independent actual work observations. No prediction from packet
     * size alone or from the biased top-N slow samples. */
    unsigned n=samples>64?64:samples;
    unsigned est=(us*n+global*8+(n+8)/2)/(n+8);
    return r151_clip(est,global/2,global>125000?250000:global*2);
}
#endif
