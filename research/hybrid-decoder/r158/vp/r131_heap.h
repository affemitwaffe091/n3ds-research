#ifndef ANI_R131_HEAP_H
#define ANI_R131_HEAP_H
#include <stdint.h>
#include <stddef.h>

enum { R131_HEAP_FAILURES=8 };
typedef struct {
    unsigned calls,grow,shrink,failures;
    uintptr_t base,limit,brk,peak;
} r131_heap_state;
typedef struct {
    unsigned sequence;
    intptr_t increment;
    uintptr_t before,limit;
    int error;
} r131_heap_failure;
void r131_heap_snapshot(r131_heap_state *out);
int r131_heap_failure_read(unsigned sequence,r131_heap_failure *out);

/* Never redirect saved past-cache budget into the ahead queue. */
static inline size_t r131_past_limit(size_t normal,unsigned requested_kib){
    size_t requested=(size_t)requested_kib*1024;
    return requested<normal?requested:normal;
}
#endif
