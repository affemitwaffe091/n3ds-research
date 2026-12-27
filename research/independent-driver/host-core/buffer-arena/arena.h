
#ifndef G1_ARENA_H
#define G1_ARENA_H
#include "g1_driver.h"
enum { G1_ARENA_PAGE=4096, G1_ARENA_SLOTS=4 };
/* Caller supplies a suitably aligned region and a platform-specific cache
 * synchronization operation. No allocation, mapping or hardware I/O here.
 * Caller must establish device ownership separately. */
typedef int (*g1_arena_sync_fn)(void *,void *,size_t,int);
typedef struct {
 unsigned char *base;
 size_t size;
 uintptr_t generation;
 g1_buffer slots[G1_ARENA_SLOTS];
 size_t requested[G1_ARENA_SLOTS];
 g1_arena_sync_fn sync;
 void *sync_ctx;
 unsigned initialized,quarantined;
} g1_arena;
int g1_arena_init(g1_arena *,void *,size_t,g1_arena_sync_fn,void *);
int g1_arena_alloc(g1_arena *,size_t,g1_buffer *);
int g1_arena_valid(const g1_arena *,const g1_buffer *);
int g1_arena_sync(g1_arena *,g1_buffer *,int);
int g1_arena_release(g1_arena *,g1_buffer *);
void g1_arena_quarantine(g1_arena *);
int g1_arena_confirm_idle(g1_arena *,int platform_confirmed);
int g1_arena_empty(const g1_arena *);
#endif
