/* Diagnostic build. Only the planner thread can write this record, and
 * only during av_new_packet. No heap probes, retries or changed ownership. */
static struct {
    void *thread;
    unsigned serial, payload, request, arena, free_list, chunks, top;
    int rc;
    const char *api;
} r125_alloc;
static void r125_failed(const char *api,size_t bytes){
    if(__atomic_load_n(&r125_alloc.thread,__ATOMIC_ACQUIRE)!=getThreadLocalStorage())return;
    if(r125_alloc.api)return;
    struct mallinfo m=mallinfo();
    r125_alloc.api=api;
    r125_alloc.request=bytes;
    r125_alloc.arena=m.arena;
    r125_alloc.free_list=m.fordblks;
    r125_alloc.chunks=m.ordblks;
    r125_alloc.top=m.keepcost;
}
extern void *__real_av_realloc(void *,size_t);
extern void *__real_av_mallocz(size_t);
void *__wrap_av_realloc(void *ptr,size_t bytes){
    void *p=__real_av_realloc(ptr,bytes);
    if(!p)r125_failed("av_realloc",bytes);
    return p;
}
void *__wrap_av_mallocz(size_t bytes){
    void *p=__real_av_mallocz(bytes);
    if(!p)r125_failed("av_mallocz",bytes);
    return p;
}
#define R125_FORMAT "r125 planner serial=%u rc=%d payload=%u padded=%u api=%s request=%u heap=%u arena=%u free_list=%u chunks=%u top=%u"
#define R125_ARGS r125_alloc.serial,r125_alloc.rc,r125_alloc.payload, \
    (unsigned)(r125_alloc.payload+AV_INPUT_BUFFER_PADDING_SIZE), \
    r125_alloc.api?r125_alloc.api:"unknown",r125_alloc.request, \
    (unsigned)__ctru_heap_size,r125_alloc.arena,r125_alloc.free_list,r125_alloc.chunks,r125_alloc.top
