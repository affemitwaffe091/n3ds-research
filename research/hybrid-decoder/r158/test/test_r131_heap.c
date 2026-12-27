#include "r131_heap.h"
#include <reent.h>
#include <assert.h>
#include <errno.h>
#include <stdio.h>
extern void *__wrap__sbrk_r(struct _reent *,ptrdiff_t);
static char memory[4096];
char *fake_heap_start=memory,*fake_heap_end=memory+sizeof memory;
static char *brk=memory;
void *__real__sbrk_r(struct _reent *r,ptrdiff_t increment){
    if(increment>fake_heap_end-brk||increment<fake_heap_start-brk){
        r->_errno=ENOMEM;return (void*)-1;
    }
    char *old=brk;brk+=increment;return old;
}
int main(void){
    struct _reent r={0};r131_heap_state st;r131_heap_failure f;
    assert(__wrap__sbrk_r(&r,3000)==memory);
    assert(__wrap__sbrk_r(&r,1000)==memory+3000);
    for(int i=1;i<=10;i++)assert(__wrap__sbrk_r(&r,100+i)==(void*)-1);
    assert(r._errno==ENOMEM);
    assert(__wrap__sbrk_r(&r,-1000)==memory+4000);
    r131_heap_snapshot(&st);
    assert(st.calls==13&&st.grow==2&&st.shrink==1&&st.failures==10);
    assert(st.base==(uintptr_t)memory&&st.limit==(uintptr_t)(memory+4096));
    assert(st.brk==(uintptr_t)(memory+3000)&&st.peak==(uintptr_t)(memory+4000));
    assert(!r131_heap_failure_read(0,&f)&&!r131_heap_failure_read(2,&f));
    for(unsigned i=3;i<=10;i++){
        assert(r131_heap_failure_read(i,&f));
        assert(f.sequence==i&&f.increment==100+(intptr_t)i&&f.error==ENOMEM);
        assert(f.before==(uintptr_t)(memory+4000)&&f.limit==(uintptr_t)(memory+4096));
    }
    assert(!r131_heap_failure_read(11,&f));
    puts("r131 heap observer: success, shrink, failure and ring wrap passed");
}
