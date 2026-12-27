#ifndef ANI_R156_TRACE_H
#define ANI_R156_TRACE_H
#include <stdint.h>
/* Targeted coded-serial windows around the original hold clusters.
 * 1-based coded serial is not presentation order. Actual PTS is stored.
 * Trace is never an input to scheduling or acceptance. */
enum { R156_MAX_REFS=8,R156_WINDOWS=6,R156_MAGIC=0x36353152 };
typedef struct {
    uint32_t first,last;
} r156_window;
static const r156_window r156_windows[R156_WINDOWS]={{1,900},{10350,11700},{12150,13050},{17550,18600},{20400,21900},{23250,24000}};
enum {R156_ROWS=6455};
static inline int r156_index(unsigned serial){
    unsigned base=0;
    for(unsigned i=0;i<R156_WINDOWS;i++){
        unsigned first=r156_windows[i].first,last=r156_windows[i].last;
        if(serial>=first&&serial<=last)return (int)(base+serial-first);
        base+=last-first+1;
    }
    return -1;
}
enum {R156_HEADER=1,R156_COMMIT=2,R156_DISPOSABLE=4,R156_CANDIDATE=8,
    R156_ELIGIBLE=16,R156_CPU=32,R156_EXACT_REF=64,R156_EXACT_TARGET=128,
    R156_UNSAFE=256,R156_LEGACY=512,R156_CLOCK=1024,R156_IDR=2048};
typedef struct {
    uint32_t serial,pts_ms,bytes,flags,col_serial,exact_col_serial,exact_kind,exact_reason,ref_count;
    uint32_t refs[R156_MAX_REFS]; /* union of active header lists, not per-MB usage */
    uint32_t slice_type,spatial,weight,x264_build,exact_supported,col_supported,list0,list1,unknown_refs;
    uint32_t commit,pred_cpu_ms,pred_mvd_ms,deadline_ms,cpu_pending,mvd_pending,ready,geometry;
    uint32_t cpu_begin,cpu_end,cpu_wait,cpu_pub,cpu_ok;
    uint32_t mvd_begin,mvd_decode,mvd_ipc,mvd_pop,mvd_capture_end,mvd_feed_end;
    uint32_t upload_begin,upload_end,texture_live,upload_vram,ready_at,consume_at,scene_first,scene_last,scene_calls,scene_ticks;
} r156_row;
typedef struct {
    uint32_t magic,version,row_bytes,rows,epochs,tick_hz,tick_div,windows;
    r156_window window[R156_WINDOWS];
} r156_header;
_Static_assert(sizeof(r156_row)==220,"r156 row wire format");
_Static_assert(sizeof(r156_header)==80,"r156 header wire format");
#endif
