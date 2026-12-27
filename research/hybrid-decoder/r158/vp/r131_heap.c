/* Passive observation of the linked newlib _sbrk_r path.
 * No logging, allocation, probing, malloc locks or extra sbrk calls here.
 * Newlib malloc serializes its sbrk requests; readers use atomic fields.
 * An observed break is the end of the last successful request, not
 * mallinfo.arena. 0 denotes no successful observed request. */
#include "r131_heap.h"
#include <reent.h>
extern char *fake_heap_start,*fake_heap_end;
extern void *__real__sbrk_r(struct _reent *,ptrdiff_t);
static r131_heap_state st;
static r131_heap_failure failures[R131_HEAP_FAILURES];
#define LOAD(x) __atomic_load_n(&(x),__ATOMIC_RELAXED)
#define STORE(x,v) __atomic_store_n(&(x),(v),__ATOMIC_RELAXED)
void *__wrap__sbrk_r(struct _reent *r,ptrdiff_t increment){
    void *result=__real__sbrk_r(r,increment);
    __atomic_add_fetch(&st.calls,1,__ATOMIC_RELAXED);
    if(result==(void*)-1){
        unsigned seq=LOAD(st.failures)+1;
        r131_heap_failure *f=&failures[(seq-1)%R131_HEAP_FAILURES];
        __atomic_store_n(&f->sequence,0,__ATOMIC_RELEASE);
        STORE(f->increment,increment);STORE(f->before,LOAD(st.brk));
        STORE(f->limit,(uintptr_t)fake_heap_end);STORE(f->error,_REENT_ERRNO(r));
        __atomic_store_n(&f->sequence,seq,__ATOMIC_RELEASE);
        __atomic_store_n(&st.failures,seq,__ATOMIC_RELEASE);
    }else{
        uintptr_t next=(uintptr_t)result+(uintptr_t)increment;
        STORE(st.brk,next);
        if(next>LOAD(st.peak))STORE(st.peak,next);
        if(increment>0)__atomic_add_fetch(&st.grow,1,__ATOMIC_RELAXED);
        if(increment<0)__atomic_add_fetch(&st.shrink,1,__ATOMIC_RELAXED);
    }
    return result;
}
void r131_heap_snapshot(r131_heap_state *out){
    out->calls=LOAD(st.calls);out->grow=LOAD(st.grow);out->shrink=LOAD(st.shrink);
    out->failures=__atomic_load_n(&st.failures,__ATOMIC_ACQUIRE);
    out->base=(uintptr_t)fake_heap_start;out->limit=(uintptr_t)fake_heap_end;
    out->brk=LOAD(st.brk);out->peak=LOAD(st.peak);
}
int r131_heap_failure_read(unsigned seq,r131_heap_failure *out){
    if(!seq)return 0;
    r131_heap_failure *f=&failures[(seq-1)%R131_HEAP_FAILURES];
    if(__atomic_load_n(&f->sequence,__ATOMIC_ACQUIRE)!=seq)return 0;
    out->sequence=seq;out->increment=LOAD(f->increment);
    out->before=LOAD(f->before);out->limit=LOAD(f->limit);out->error=LOAD(f->error);
    return __atomic_load_n(&f->sequence,__ATOMIC_ACQUIRE)==seq;
}
