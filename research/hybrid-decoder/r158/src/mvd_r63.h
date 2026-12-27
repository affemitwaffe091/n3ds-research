/* Isolated reference import feasibility test. No production playback hooks
 * active unless one-shot QA explicitly enables import. */
#include <libavcodec/avcodec.h>
#include <libavutil/pixfmt.h>
#include <libavutil/opt.h>
#include "r75_motion.h"
#include "mvd_r95_pixels.h"
#include "r99_schedule.h"
#include "r101_schedule.h"
#include "r104_schedule.h"
#include "r105_deadline.h"
#include "r132.h"
#include "r149_plan.h"
#include "r153_capture.h"
#include "r151_cost.h"
#include "r151_horizon.h"
extern const uint8_t *r63_import;
extern unsigned r63_import_mbs,r63_import_error;
extern int r65_fused,r65_profile,r66_bypass;
extern const uint8_t *r66_hw;
extern unsigned r66_bypassed,r66_spatial_checked;
extern int r149_ref_current,r149_target_current;
extern unsigned r149_ref_direct,r149_target_direct;
extern uint64_t r66_state_ticks;
extern int r67_variant;
extern int r118_meta_sparse;
extern uint64_t r118_meta_inactive_bytes;
extern unsigned r67_full,r67_blocks,r67_copies,r67_hits;
extern uint64_t r67_copy_ticks,r67_expand_ticks;
extern void r67_reset(void);
extern int r133_begin(void);
extern unsigned r133_frames,r133_direct,r133_bad,r152_exact_views,r152_exact_blocks;
extern uint64_t r152_exact_ticks;
extern uint64_t r133_ticks,r133_avoided;
extern int r69_mode,r74_flags;
extern int r106_mode,r106_verify,r110_mode;
extern uint32_t r106_verify_hash;
extern unsigned r106_pictures,r106_mbs,r106_cavlc_pictures,r106_types[4];
extern uint64_t r106_clear_ticks,r106_parse_ticks,r106_geom_ticks;
extern void r106_reset(void);
extern int vp_r108_enable;
extern uint64_t r108_parse_sample,r108_geom_sample;
extern unsigned r108_parse_n,r108_geom_n;
extern int r109_mode,r109_async;
extern unsigned r109_rows,r109_peak,r109_enqueued,r109_consumed;
extern uint64_t r109_merge_ticks,r109_enqueue_ticks,r109_wait_ticks;
extern void r109_init(void),r109_stop(void),r109_worker(void*);
extern int r109_finish(void);
static LightEvent r109_work_event,r109_space_event;
void r109_work_signal(void){LightEvent_Signal(&r109_work_event);}
void r109_space_signal(void){LightEvent_Signal(&r109_space_event);}
void r109_work_wait(void){LightEvent_WaitTimeout(&r109_work_event,1000000);}
void r109_space_wait(void){LightEvent_WaitTimeout(&r109_space_event,1000000);}
static unsigned r109_profile_n,r109_profile_rows,r109_profile_peak;
static u64 r109_profile_merge,r109_profile_enqueue,r109_profile_wait;

typedef struct {unsigned seq,us,wait,publish,parse,geom,pn,gn,bytes;double pts;unsigned merge,enqueue,rowwait,rows;} r108_tail;
static r108_tail r108_top[3];
static double r88_pts[180];
static unsigned r108_hist[101],r108_count,r108_sum,r108_last;
static unsigned r108_percentile(unsigned percent){
    unsigned target=(r108_count*percent+99)/100,total=0;
    for(unsigned i=0;i<101;i++){total+=r108_hist[i];if(total>=target)return i*5;}
    return 500;
}
static void r108_tail_flush(void){
    if(!r108_count)return;
    app_log("r108 cpu tail n=%u mean_us=%u p95_bucket_ms=%u p99_bucket_ms=%u max_us=%u",
        r108_count,r108_sum/r108_count,r108_percentile(95),r108_percentile(99),r108_top[0].us);
    for(unsigned j=0;j<3&&r108_top[j].us;j++){
        r108_tail *t=&r108_top[j];
        app_log("r108 slow serial=%u pts=%.3f compute_us=%u meta_us=%u publish_us=%u parse_sample_us=%u/%u geometry_sample_us=%u/%u bytes=%u",
            t->seq,t->pts,t->us,t->wait,t->publish,t->parse,t->pn,t->geom,t->gn,t->bytes);
        if(r109_mode)app_log("r109 slow serial=%u row_merge_us=%u row_enqueue_us=%u row_wait_us=%u rows=%u",t->seq,t->merge,t->enqueue,t->rowwait,t->rows);
    }
    memset(r108_hist,0,sizeof r108_hist);memset(r108_top,0,sizeof r108_top);
    r108_count=r108_sum=0;r108_last=(unsigned)osGetTime();
}
static void r108_tail_add(r108_tail t){
    unsigned b=t.us/5000;if(b>100)b=100;
    r108_hist[b]++;r108_count++;r108_sum+=t.us;
    for(unsigned i=0;i<3;i++)if(t.us>r108_top[i].us){
        for(unsigned j=2;j>i;j--)r108_top[j]=r108_top[j-1];
        r108_top[i]=t;break;
    }
    if((unsigned)osGetTime()-r108_last>=5000)r108_tail_flush();
}

extern uint32_t r69_digest[3];
extern unsigned r69_mbs,r69_intra;
extern uint64_t r69_digest_ticks;
static int r69_capture,r69_limit,r69_concurrent;
static u8 *r69_packed[180];
static u32 r69_expected_digest[180][3];
static unsigned r69_digest_count,r69_digest_bad,r69_total_mbs,r69_total_intra;
static u64 r69_digest_total,r69_cpu_start,r69_cpu_end;
static int r69_worker_ok;
static unsigned r69_worker_done;
static Thread r69_thread;
/* r71: fixed-size fixture-owned snapshots, single producer/core2 consumer.
 * The release/acquire frontier publishes all bytes before worker access. */
static int r71_active,r71_count,r71_verify,r71_nohash,r88_live_wait;
static unsigned r71_targets[180],r71_disposable[180],r71_captured[180];
static unsigned r71_frontier,r71_abort,r88_cancelled;
/* First failure is latched before propagating abort; cancellation is separate.
 * No lock acquisition or SD I/O on the failing path. */
void hy120_fault(const char *worker,const char *file,const char *func,unsigned line,unsigned id,int code,const u32 *words,unsigned spare,unsigned selected);
static void r120_reset(void);
static void r120_dump(void);
#define R120_FAULT(w,id,code) hy120_fault(w,__FILE__,__func__,__LINE__,id,(int)(code),NULL,~0u,~0u)
#define R120_RET(w,id,code,ret) (R120_FAULT(w,id,code),(ret))
#define R120_MVD(c,id,code,selected,ret) (hy120_fault("mvd",__FILE__,__func__,__LINE__,id,(int)(code),(c)->q,(c)->spare,selected),(ret))

static LightEvent r71_event;
static u64 r71_wait_ticks,r71_capture_ticks;
static unsigned r71_cpu_ready;
static unsigned r71_capture_count;
static int r90_stream;
#define R93_SLOTS 180u
static unsigned r93_serial[180],r93_input_order[180],r93_dead_after[180];
static r149_node r149_nodes[180];
static unsigned r152_skipped_serial[180],r152_raw_skipped,r153_unexpected_raw;
static unsigned r103_unsafe_col[180];
static unsigned r149_targets[180],r149_reasons[5],r149_planned_refs,r149_committed_refs,r149_done_refs,
    r149_ref_us,r149_assigned_targets,r149_done_targets,r149_legacy,r149_requests;
static u64 r149_ref_ticks;
static r151_tracker r151_costs;
/* Planner-owned packet lengths; packet retirement never clears these. */
static unsigned r151_bytes[180];
static unsigned r151_events[7],r151_evaluated,r151_swap_held,r151_exact_eval,r151_exact_held;
int r149_ref_matches(unsigned id,int col,int b){
    return id<180&&r149_nodes[id].serial==__atomic_load_n(&r93_serial[id],__ATOMIC_ACQUIRE)&&
        r149_nodes[id].exact&&r149_nodes[id].kind==(b?R149_BREF:R149_ROOT)&&(!b||r149_nodes[id].col==col);
}
static unsigned r149_extra_pending(unsigned cost){
    if(!r149_enabled)return 0;
    unsigned committed=__atomic_load_n(&r149_committed_refs,__ATOMIC_ACQUIRE);
    unsigned done=__atomic_load_n(&r149_done_refs,__ATOMIC_ACQUIRE);
    uint64_t work=(uint64_t)(committed>done?committed-done:0)*__atomic_load_n(&r149_ref_us,__ATOMIC_ACQUIRE);
    cost=cost?cost:1;return (unsigned)((work+cost-1)/cost);
}
static unsigned r93_packet_head,r93_reuses,r93_peak_slots;
int r93_slot_for_pts(int64_t pts){
    if(pts<0||pts>=0xffffffffLL)return -1;
    if(!r90_stream)return pts<180?(int)pts:-1;
    unsigned serial=(unsigned)pts+1;
    for(unsigned i=0;i<180;i++)
        if(__atomic_load_n(&r93_serial[i],__ATOMIC_ACQUIRE)==serial)return i;
    return -1;
}
int r93_before(unsigned a,unsigned b){
    if(a>=180||b>=180)return 0;
    if(!r90_stream)return a<b;
    unsigned sa=__atomic_load_n(&r93_serial[a],__ATOMIC_ACQUIRE);
    unsigned sb=__atomic_load_n(&r93_serial[b],__ATOMIC_ACQUIRE);
    return sa&&sb&&sa<sb;
}
static unsigned r90_plan_count,r90_eof,r90_cpu_cursor,r90_meta_used[180];
static unsigned r104_discovered,r104_defer,r104_cpu_waiting,r104_geometry_waiting;
static unsigned r104_reasons[5],r104_gop_relative,r104_peak_uncommitted,r104_peak_ready;
static unsigned r104_sample_ready,r104_sample_ms,r104_blocked[5],r104_peak_behind;
static int r104_growth;
static u64 r104_block_ticks[5],r104_block_last;
static unsigned r104_block_kind;
/* Per-slot monotonic timing, published before ready flags. No new frame pools. */
static unsigned r105_commit_ms[180],r105_pred_ms[180],r105_deadline_ms[180],r105_deadline_valid[180];
static unsigned r105_geom_ms[180],r105_tex_ms[180],r105_meta_ms[180];
static unsigned r105_cpu_serial,r105_meta_slot,r105_texture_full;
static unsigned r105_cost[3],r105_cal_count[3],r105_cal_abs[3],r105_late[3];
static int r105_bias[3],r105_cal_signed[3];
static unsigned r105_override[2],r105_missed_ms[3],r105_trace_count[4];
static unsigned r105_low,r105_empty,r105_held,r105_empty_start,r105_last_trace,r105_last_kind;
static unsigned r105_critical[8],r105_ready_behind,r105_event_dropped;
static unsigned r105_clock_valid;static double r105_clock;
static unsigned r105_empty_serial,r105_empty_kind,r105_empty_prediction,r105_empty_age,r105_empty_behind,r105_empty_meta;
static double r105_empty_media;


static unsigned r90_order_n,r90_ref_live[180],r90_uses[180],r90_retired[180],r90_last_meta[180];
/* All decisions remain on the producer thread. A reference can be skipped
 * only when the planner proves it is no longer live and no target needs it. */
static unsigned r96_window=12,r96_budget_num=1,r96_budget_den=3,r96_selective=1;
static unsigned r96_meta_skipped,r96_meta_conservative,r96_meta_needed;
static u64 r96_plan_wait,r96_plan_ticks,r96_input_ticks;
static unsigned r111_cap=450; /* per mille, zero selects adaptive */
static unsigned r99_adaptive=1,r101_rolling=1;
static r101_history r101_hist;
static unsigned r101_gop_n,r101_gop_seq,r101_gop_disposable,r101_gop_eligible,r101_gop_assigned,r101_gop_reasons[4];
static unsigned r99_cpu_us=75000,r99_mvd_us=48000,r99_cpu_done,r99_mvd_done;
static unsigned r99_eligible,r99_rejected,r99_peak_pending;
static unsigned r100_progressive=1;
static unsigned r100_idr[180],r100_idrs,r100_boundary_pending;
static unsigned r100_boundary_ready,r100_boundary_seq;
static u64 r100_boundary_start;



extern AVCodecContext *r90_plan_ctx,*r94_header_ctx,*r95_cpu_ctx;
extern void r95_diag_reset(void);
extern int r95_packet(AVCodecContext*,unsigned,const AVPacket*);
extern void r95_diag_report(void);
/* The producer publishes an immutable prefix, then completes the same owned
 * snapshot. The existing captured flag always denotes the complete buffer. */
static int r113_test,r113_split;
int r114_defer;
static int r114_trace,r114_scan;
/* Protected by r88_guard: retain the immutable early snapshot until
 * authoritative output verifies the same serial and physical surface. */
static unsigned r115_pending_serial[180],r115_pending_bus[180];
enum {R114_LIMIT=512};
static int r116_mode,r116_budget;
static unsigned r116_count,r116_seen,r116_bad,r116_select_skip;
static struct r116_assignment {
    unsigned serial,bytes,hash,flags,col,refs[32],nrefs,choose;
    int poc,frame_num;
    double pts;
} r116_plan[R114_LIMIT];
static u64 r116_cost[10]; /* early lock wait/hold, cache, alloc, copy, signal, late cache/compare, late lock, pin duration */
static u64 r116_pin_tick[180];
static unsigned r116_pins,r116_peak_pins;
static unsigned r116_ref_ready[512];
static u64 r116_tex[512],r116_ready[512],r116_draw[512],r116_consume[512];
static unsigned r116_cpu_cost[48],r116_cpu_sum;
/* QA-only matched workload trace. No per-picture SD writes. */
static int r118_mode,r118_active;
/* r118c QA modes: explicit pool size and workload-aware placement. */
static unsigned r118c_vram,r118c_policy;
/* Opt-in pool experiment. Counts are cumulative per playback, not per GOP. */
static unsigned r119_requested;
static struct {unsigned uploads[2],refs[2],peak,full;u64 ticks[2];} r119_stats;
static unsigned char r119_residency[180];
static struct r118c_life {
    u64 reclaim,dpb_dead,uses_zero;
    unsigned slot,live,live_vram,ready,geometry,planned,uses,dpb,free_vram,free_linear,prefer_vram;
} r118c_rows[R114_LIMIT];
static struct r118c_life *r118c_row(unsigned id){
    if(!r118_active||!r118c_vram||!r90_stream||id>=180)return NULL;
    unsigned serial=r93_serial[id];
    return serial&&serial<=R114_LIMIT?&r118c_rows[serial-1]:NULL;
}
static unsigned r118_copy_checks,r118_copy_bad,r118_copy_fast,r118_copy_fallback;
static struct r118_row {
    u64 cpu_begin,cpu_end,cpu_wait,upload_begin,upload_end,scene_ticks,feed_begin,feed_end,ipc_first,ipc_last,ipc_ticks,rect_copy_ticks;
    u64 meta_expand_ticks,parse_sample_ticks,geom_sample_ticks;
    unsigned parse_samples,geom_samples,meta_blocks;
    unsigned upload_bytes,upload_vram,rect_bytes,scene_calls,scene_rects,ipc_calls;
} r118_rows[R114_LIMIT];
static struct r118_row *r118_row(unsigned serial){
    return r118_active&&serial&&serial<=R114_LIMIT?&r118_rows[serial-1]:NULL;
}

static u64 r114_epoch;
static struct r114_row {
    u64 submit,decode,pop,pub,cpu,request,ready,geom,ipc;
    unsigned dec_count,pop_count,offset,ref,first_mb,deadline,deadline_valid,commit_ms,flags;
    int poc,frame_num;unsigned decode_words[16];
    double pts;
} r114_rows[R114_LIMIT];
static struct r114_row *r114_record(unsigned serial){
    return r114_trace&&serial&&serial<=R114_LIMIT?&r114_rows[serial-1]:NULL;
}
void r114_header(unsigned serial,int poc,int frame_num){
    struct r114_row *a=r114_record(serial);
    if(a){a->poc=poc;a->frame_num=frame_num;}
}
void r114_first_direct(unsigned serial,unsigned mb){
    struct r114_row *a=r114_record(serial);
    if(a&&!a->first_mb)a->first_mb=mb+1;
}

static unsigned r113_prefix[180];
static struct r113_time {u64 submit,pop,publish;} r113_time[180];
static struct r113_stat {
    unsigned reads,blocked,early,tails;
    u64 submit_pop,pop_pub,wake,tail,wait;
} r113_stat;
static int r95_shared_enabled=1,r95_geometry_check;
static uint32_t r95_geometry_hash;
static r95_pixels r95_cpu_pixels;
static int r95_cpu_buffer(AVCodecContext *av,AVFrame *f,int flags){
    return r95_pixels_get(&r95_cpu_pixels,av,f,flags,r95_shared_enabled);
}
extern unsigned r94_header_done;
static unsigned r94_headers;
static u64 r94_header_ticks;
extern int r90_plan_dpb(AVCodecContext*,unsigned*,unsigned);

static Thread r71_thread;
extern int r73_mode;
static unsigned r73_n,r73_refs,r73_need_count,r73_schedule,r73_live_count,r73_peak;


static unsigned r73_col[180],r73_needed[180];
static const u8 r73_marker=1;
int r73_needed_id(unsigned id){return id<r73_n&&r73_needed[id];}
int r73_dependency(unsigned id,unsigned col){
    if(id>=r73_n||!r93_before(col,id)||r71_disposable[col]||!r71_targets[id])return 0;
    if(r73_mode==1){r73_col[id]=col;return 1;}
    int ok=r73_col[id]==col&&(r90_stream||r73_needed[col]);
    if(r90_stream&&!ok)app_log("r91 dependency mismatch id=%u actual=%u planned=%u",id,col,r73_col[id]);
    return ok;
}
static int r66_one_slice(const u8 *p,unsigned n){
    unsigned vcl=0;
    for(unsigned i=0;i+3<n;i++)if(!p[i]&&!p[i+1]&&p[i+2]==1){
        unsigned t=p[i+3]&31;
        if(t==1||t==5)vcl++;
        else if((t>=2&&t<=4)||t==14||t==20||t==21)return 0;
    }
    return vcl==1;
}
extern uint64_t r65_entropy,r65_recon,r65_copy,r65_calls,r65_recon_calls;
extern int r65_export_meta(AVCodecContext*,unsigned,const char*);
static int r65_suite,r65_dump;
static unsigned r65_meta_count;
static const u8 *r65_src;
static u64 r65_ref_entropy,r65_ref_copy,r65_b_entropy,r65_b_recon,r65_b_other,r65_b_calls;
static int r65_selected(unsigned id){return id==0||id==1||id==2||id==4||id==6||id==7;}

#define R63_N 36
#define R63_Y (1920u*1088u)
#define R63_BYTES (R63_Y*3/2)
static int r63_mode,r63_tw,r63_th;
static const u8 *r63_data[180];
static unsigned r63_len[180];
/* Borrowed pointer is published with the planned slot, and only cleared
 * after the CPU cursor and MVD completion pass that coded serial. */
static AVBufferRef *r131_slot_buf[180];
static unsigned r131_plan_refs,r131_cpu_refs,r131_plan_fail,r131_cpu_fail;
static uint64_t r131_plan_copy,r131_cpu_copy;
/* Ref only the immutable backing, never copy source flags, side data,
 * opaque fields or timestamps. Decoder descriptors remain independent. */
static int r131_bind(AVPacket *pkt,AVBufferRef *buf,const u8 *data,unsigned len){
    if(!buf||!data||!len)return AVERROR(EINVAL);
    AVBufferRef *ref=av_buffer_ref(buf);
    if(!ref)return AVERROR(ENOMEM);
    pkt->buf=ref;pkt->data=(u8*)data;pkt->size=len;
    return 0;
}
static u32 r63_oracle[180];
static unsigned r63_seen[180],r63_expected[180];
static u8 *r63_nv;
static AVCodecContext *r63_sw;
static AVFrame *r63_frame;
static AVPacket *r63_pkt;
static unsigned r63_raw_ok,r63_refs,r63_targets,r63_output,r63_bad,r63_other;
static u64 r63_detile_ticks,r63_ref_ticks,r63_target_ticks,r63_hash_ticks;
static double r63_ms(u64 x){return x*1000.0/SYSCLOCK_ARM11;}
static u32 r63_hash_nv(const u8 *p)
{
    u32 h=2166136261u;
    for(unsigned y=0;y<1080;y++)for(unsigned x=0;x<1920;x++)h=(h^p[y*1920+x])*16777619u;
    p+=R63_Y;
    for(unsigned y=0;y<540;y++)for(unsigned x=0;x<1920;x++)h=(h^p[y*1920+x])*16777619u;
    return h;
}
static u32 r63_hash_frame(const AVFrame *f)
{
    u32 h=2166136261u;
    for(unsigned y=0;y<1080;y++)for(unsigned x=0;x<1920;x++)h=(h^f->data[0][y*f->linesize[0]+x])*16777619u;
    for(unsigned y=0;y<540;y++)for(unsigned x=0;x<960;x++){
        h=(h^f->data[1][y*f->linesize[1]+x])*16777619u;
        h=(h^f->data[2][y*f->linesize[2]+x])*16777619u;
    }
    return h;
}
static void r63_detile(const u8 *src,unsigned tw,unsigned th)
{
    /* Tile rows in raster order; independently checked against linear
     * decode of identical AU IDs. Width is byte width for both planes. */
    for(unsigned plane=0;plane<2;plane++){
        unsigned height=plane?544:1088;
        const u8 *s=src+(plane?R63_Y:0);u8 *d=r63_nv+(plane?R63_Y:0);
        for(unsigned y=0;y<height;y+=th)for(unsigned x=0;x<1920;x+=tw)
            for(unsigned row=0;row<th;row++){
                memcpy(d+(y+row)*1920+x,s+row*tw,tw);
                if(row==th-1)s+=tw*th;
            }
    }
}
static int r63_receive(void)
{
    int rc;
    while((rc=avcodec_receive_frame(r63_sw,r63_frame))==0){
        int64_t id=r93_slot_for_pts(r63_frame->pts);
        if(id<0||id>=(r73_n?r73_n:R63_N)||!r63_expected[id]||r63_seen[id]||
           r63_frame->format!=AV_PIX_FMT_YUV420P||r63_frame->width!=1920||
           r63_frame->height!=1080||r63_frame->decode_error_flags){
            app_log("r63 invalid CPU frame id=%lld size=%dx%d errors=%u",(long long)id,
                r63_frame->width,r63_frame->height,r63_frame->decode_error_flags);return 0;
        }
        if(r69_mode>=2){
            /* Pixel buffers are intentionally not reconstructed. Count
             * outputs and validate IDs only; never inspect/display pixels. */
            __atomic_store_n(&r63_seen[id],1,__ATOMIC_RELEASE);r63_output++;av_frame_unref(r63_frame);continue;
        }
        u64 t=svcGetSystemTick();
        u32 hash=r63_hash_frame(r63_frame);
        r63_hash_ticks+=svcGetSystemTick()-t;
        r63_seen[id]=1;r63_output++;
        if(hash!=r63_oracle[id]){
            r63_bad++;
            app_log("r63 CPU mismatch id=%lld target=%u expected=%08lx got=%08lx",
                (long long)id,r63_expected[id]==2,r63_oracle[id],hash);
        }
        av_frame_unref(r63_frame);
    }
    if(rc==AVERROR(EAGAIN)||rc==AVERROR_EOF)return 1;
    app_log("r63 CPU receive rc=%d",rc);return 0;
}
static int r63_cpu_open(void)
{
    const AVCodec *codec=avcodec_find_decoder(AV_CODEC_ID_H264);
    if(!codec)return 0;
    r63_sw=avcodec_alloc_context3(codec);r63_frame=av_frame_alloc();r63_pkt=av_packet_alloc();
    if(!r63_sw||!r63_frame||!r63_pkt)return 0;
    r63_sw->thread_count=1;r63_sw->thread_type=0;
    r63_sw->err_recognition=AV_EF_EXPLODE;
    if(r90_stream&&r69_mode>=2&&r73_mode==2){
        r63_sw->get_buffer2=r95_cpu_buffer;
        r63_sw->export_side_data|=AV_CODEC_EXPORT_DATA_FILM_GRAIN;
        __atomic_store_n(&r95_cpu_ctx,r63_sw,__ATOMIC_RELEASE);
    }
    av_opt_set_int(r63_sw->priv_data,"enable_er",0,0);
    return avcodec_open2(r63_sw,codec,NULL)>=0;
}
static void r63_cpu_close(void)
{
    r63_import=NULL;av_packet_free(&r63_pkt);av_frame_free(&r63_frame);avcodec_free_context(&r63_sw);
    __atomic_store_n(&r95_cpu_ctx,NULL,__ATOMIC_RELEASE);r95_pixels_close(&r95_cpu_pixels);
}
static int r63_cpu(unsigned id)
{
    int disposable=h264_disposable_access(r63_data[id],r63_len[id],0);
    /* Reference chain must still be entropy parsed to recover MV metadata.
     * Decode about one half of disposable AUs, omit the others altogether. */
    if(disposable&&!r90_stream&&(r71_count?!r71_targets[id]:(r63_other++&1)))return 1;
    int header_only=r90_stream&&disposable&&!r71_targets[id];
    int target=disposable&&!header_only;
    int packet_rc;
    if(r90_stream&&r131_slot_buf[id]){
        packet_rc=r131_bind(r63_pkt,r131_slot_buf[id],r63_data[id],r63_len[id]);
        if(packet_rc<0){r131_cpu_fail++;R120_FAULT("cpu-packet",id,packet_rc);return 0;}
        r131_cpu_refs++;
    }else{
        packet_rc=av_new_packet(r63_pkt,r63_len[id]);
        if(packet_rc<0){if(r90_stream){r131_cpu_fail++;R120_FAULT("cpu-packet",id,packet_rc);}return 0;}
        memcpy(r63_pkt->data,r63_data[id],r63_len[id]);
        if(r90_stream)r131_cpu_copy+=r63_len[id];
    }
    r63_pkt->pts=r63_pkt->dts=r90_stream?(int64_t)__atomic_load_n(&r93_serial[id],__ATOMIC_ACQUIRE)-1:id;
    if(r90_stream&&!r95_packet(r63_sw,id,r63_pkt)){av_packet_unref(r63_pkt);return 0;}
    r63_expected[id]=header_only?3:target?2:1;
    r63_sw->skip_loop_filter=target&&r69_mode<2?AVDISCARD_DEFAULT:AVDISCARD_ALL;
    r149_ref_current=r149_enabled&&r90_stream&&!disposable&&r149_nodes[id].exact;
    r149_target_current=r149_enabled&&r90_stream&&target&&r149_targets[id];
    int exact_ref=r149_ref_current,exact_target=r149_target_current;
    r63_import=(target||header_only||exact_ref)?NULL:r65_fused?r65_src:r63_nv;r63_import_mbs=r63_import_error=0;
    r65_entropy=r65_recon=r65_copy=r65_calls=r65_recon_calls=0;
    r65_profile=r65_suite;
    for(unsigned i=0;i<3;i++)r69_digest[i]=2166136261u;
    r69_mbs=r69_intra=0;r69_digest_ticks=0;
    u64 t=svcGetSystemTick();
    if(header_only){
        r94_header_done=0;
        __atomic_store_n(&r94_header_ctx,r63_sw,__ATOMIC_RELEASE);
    }
    int rc=avcodec_send_packet(r63_sw,r63_pkt);
    if(header_only)__atomic_store_n(&r94_header_ctx,NULL,__ATOMIC_RELEASE);
    u64 dt=svcGetSystemTick()-t;
    r149_ref_current=r149_target_current=0;
    r63_import=NULL;r65_profile=0;av_packet_unref(r63_pkt);
    if(rc<0||r63_import_error||(header_only?!r94_header_done:(!target&&r63_import_mbs!=8160))){
        app_log(__atomic_load_n(&r88_cancelled,__ATOMIC_ACQUIRE)?"r107 CPU cancelled slot=%u serial=%u target=%d header=%d bytes=%u rc=%d import_mbs=%u error=%u":"r94 CPU send failed slot=%u serial=%u target=%d header=%d bytes=%u rc=%d import_mbs=%u error=%u",
            id,r90_stream?r93_serial[id]:id+1,target,header_only,r63_len[id],rc,r63_import_mbs,r63_import_error);return 0;
    }
    if(header_only){r94_headers++;r94_header_ticks+=dt;return r63_receive();}
    if(exact_ref){
        r149_ref_ticks+=dt;
        unsigned us=(unsigned)(r63_ms(dt)*1000.0);
        unsigned prev=__atomic_load_n(&r149_ref_us,__ATOMIC_RELAXED);
        __atomic_store_n(&r149_ref_us,r99_ewma(prev,us,1000,250000),__ATOMIC_RELEASE);
        if(r151_collect)r151_observe(&r151_costs,R151_EXACT_REF,r63_len[id],us);
        __atomic_add_fetch(&r149_done_refs,1,__ATOMIC_RELEASE);
    }
    if(exact_target)r149_done_targets++;
    if(r69_mode&&target&&r73_mode!=1){
        if(r69_mbs!=8160){app_log("r69 incomplete syntax id=%u mbs=%u",id,r69_mbs);return 0;}
        r69_total_mbs+=r69_mbs;r69_total_intra+=r69_intra;r69_digest_total+=r69_digest_ticks;
        if(r69_mode==1)memcpy(r69_expected_digest[id],r69_digest,sizeof r69_digest);
        if(r69_mode==2){
            unsigned bad=0;for(unsigned i=0;i<3;i++)bad|=(r69_expected_digest[id][i]!=r69_digest[i])<<i;
            if(bad){r69_digest_bad++;app_log("r69 syntax mismatch id=%u mask=%u",id,bad);}
        }
        if(r69_mode<3)r69_digest_count++;
        if(!r71_active||r69_mode!=3)app_log("r69 syntax id=%u mbs=%u intra=%u type=%08lx coeff=%08lx pred=%08lx",id,r69_mbs,r69_intra,r69_digest[0],r69_digest[1],r69_digest[2]);
    }
    if(r65_suite){
        if(target){
            r65_b_entropy+=r65_entropy;r65_b_recon+=r65_recon;r65_b_calls+=r65_calls;
            if(dt>=r65_entropy+r65_recon)r65_b_other+=dt-r65_entropy-r65_recon;
        }else{r65_ref_entropy+=r65_entropy;r65_ref_copy+=r65_copy;}
        if(r65_dump&&r65_selected(id)&&!target){
            char path[128];snprintf(path,sizeof path,DIR "/r65-%02u-sw.bin",id);
            if(!r65_export_meta(r63_sw,id,path)){app_log("r65 metadata export failed id=%u",id);return 0;}
            r65_meta_count++;
        }
    }
    if(target){r63_targets++;r63_target_ticks+=dt;}
    else{r63_refs++;r63_ref_ticks+=dt;}
    if(r73_mode!=1&&(!r71_active||r69_mode!=3))app_log("r63 CPU job id=%u target=%d ms=%.3f imported_mbs=%u",id,target,r63_ms(dt),r63_import_mbs);
    return r63_receive();
}
static int r63_raw(u8 *work,unsigned size,u32 bus,unsigned id,unsigned layout,unsigned submitted)
{
    u32 base=osConvertVirtToPhys(work);
    if(id>=(r73_n?r73_n:R63_N)||bus<base||size<R63_BYTES||bus-base>size-R63_BYTES)return 0;
    u8 *src=work+(bus-base);
    if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,R63_BYTES)))return 0;
    if(r63_mode==1){
        if(layout)return 0;
        r63_oracle[id]=r63_hash_nv(src);r63_raw_ok++;return 1;
    }
    if(layout!=1)return 0;
    if(!r63_tw){
        static const unsigned dims[][2]={{8,4},{4,4},{16,4},{16,16},{8,8},{4,8},{32,4}};
        unsigned matches=0;
        for(unsigned i=0;i<sizeof dims/sizeof dims[0];i++){
            r63_detile(src,dims[i][0],dims[i][1]);
            if(r63_hash_nv(r63_nv)==r63_oracle[id]){
                r63_tw=dims[i][0];r63_th=dims[i][1];matches++;
            }
        }
        app_log("r63 tile layout matches=%u tile=%dx%d id=%u",matches,r63_tw,r63_th,id);
        if(matches!=1)return 0;
    }
    if(r65_suite&&r63_mode==3&&r65_fused){
        if(id+1!=submitted||r63_tw!=8||r63_th!=4)return 0;
        if(r65_dump&&r65_selected(id)){
            const unsigned mvbytes=8160u*64;
            if(size<R63_BYTES+mvbytes||bus-base>size-R63_BYTES-mvbytes)return 0;
            if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)(src+R63_BYTES),mvbytes)))return 0;
            char path[128];snprintf(path,sizeof path,DIR "/r65-%02u-hw.bin",id);
            FILE *f=fopen(path,"wb");if(!f)return 0;
            int ok=fwrite(src+R63_BYTES,1,mvbytes,f)==mvbytes;if(fclose(f))ok=0;
            if(!ok)return 0;
            app_log("r65 metadata id=%u work_offset=%lu bytes=%u",id,bus-base+R63_BYTES,mvbytes);
        }
        if(r66_bypass){
            const unsigned mvbytes=8160u*64;
            if(size<R63_BYTES+mvbytes||bus-base>size-R63_BYTES-mvbytes)return 0;
            if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)(src+R63_BYTES),mvbytes)))return 0;
            r66_hw=src+R63_BYTES;
            if(r69_capture&&!h264_disposable_access(r63_data[id],r63_len[id],0)){
                if(r69_packed[id])return 0;
                r69_packed[id]=malloc(mvbytes);if(!r69_packed[id])return 0;
                memcpy(r69_packed[id],r66_hw,mvbytes);
            }
        }
        r65_src=src;int ok=r63_cpu(id);r65_src=NULL;r66_hw=NULL;return ok;
    }
    u64 t=svcGetSystemTick();r63_detile(src,r63_tw,r63_th);
    r63_detile_ticks+=svcGetSystemTick()-t;
    if(r63_hash_nv(r63_nv)!=r63_oracle[id]){
        app_log("r63 tiled hash mismatch id=%u",id);return 0;
    }
    r63_raw_ok++;
    if(r63_mode==3){
        /* Ref import is only valid if raw decoder returns same coded AU
         * synchronously. Never guess a future/recycled DPB picture. */
        if(id+1!=submitted){app_log("r63 raw order rejected id=%u submitted=%u",id,submitted);return 0;}
        return r63_cpu(id);
    }
    return 1;
}

static void r69_reset_counters(void){
    r67_reset();r106_reset();r67_variant=3;r66_bypassed=r66_spatial_checked=0;r66_state_ticks=0;
    memset(r63_seen,0,sizeof r63_seen);memset(r63_expected,0,sizeof r63_expected);
    r63_refs=r63_targets=r63_output=r63_bad=r63_other=0;
    r94_headers=0;r94_header_ticks=0;
    r63_ref_ticks=r63_target_ticks=r63_hash_ticks=0;
    r65_ref_entropy=r65_ref_copy=r65_b_entropy=r65_b_recon=r65_b_other=r65_b_calls=0;
    r69_digest_count=r69_digest_bad=r69_total_mbs=r69_total_intra=0;r69_digest_total=0;
}
static int r69_cpu_run(int mode){
    r69_reset_counters();r69_mode=mode;r65_suite=r65_fused=r66_bypass=1;
    int ok=r63_cpu_open();
    r69_cpu_start=svcGetSystemTick();
    for(unsigned i=0;i<R63_N&&ok;i++){
        int disposable=h264_disposable_access(r63_data[i],r63_len[i],0);
        if(!disposable&&!r69_packed[i]){ok=0;break;}
        r66_hw=r65_src=r69_packed[i];
        ok=r63_cpu(i);
    }
    if(ok)ok=avcodec_send_packet(r63_sw,NULL)>=0&&r63_receive();
    r69_cpu_end=svcGetSystemTick();
    ok=ok&&r63_refs==23&&r63_targets==7&&r63_output==30&&r66_bypassed==23&&
        r69_total_mbs==57120&&!r69_digest_bad;
    if(mode==2)ok=ok&&r69_digest_count==7;
    app_log("r69 CPU result mode=%d pass=%d refs=%u targets=%u emitted=%u mbs=%u intra=%u digest_count=%u digest_bad=%u ref_ms=%.3f target_ms=%.3f digest_ms=%.3f entropy_ms=%.3f pixels_ms=%.3f recon_ms=%.3f copy_meta_ms=%.3f expand_ms=%.3f wall=%.3f",
        mode,ok,r63_refs,r63_targets,r63_output,r69_total_mbs,r69_total_intra,r69_digest_count,r69_digest_bad,
        r63_ms(r63_ref_ticks),r63_ms(r63_target_ticks),r63_ms(r69_digest_total),r63_ms(r65_b_entropy),
        r63_ms(r65_ref_copy),r63_ms(r65_b_recon),r63_ms(r67_copy_ticks),r63_ms(r67_expand_ticks),
        r63_ms(r69_cpu_end-r69_cpu_start));
    r63_cpu_close();r67_reset();r69_mode=r65_suite=r65_fused=r66_bypass=r67_variant=0;
    r66_hw=r65_src=NULL;return ok;
}
static void r69_worker(void *arg){
    (void)arg;
    r69_worker_ok=r69_cpu_run(3);
    __atomic_store_n(&r69_worker_done,1,__ATOMIC_RELEASE);
}

static int r81_live,r81_defer,r81_pending;
static int r81_publish(unsigned id);
static void r71_worker(void *arg){
    (void)arg;
    r69_reset_counters();r69_mode=r71_verify?2:3;r65_suite=r65_fused=r66_bypass=1;
    int ok=r133_begin()&&r63_cpu_open();if(!ok)R120_FAULT("cpu",180,-1);
    Thread merger=NULL;
    r109_async=0;
    r109_profile_n=r109_profile_rows=r109_profile_peak=0;
    r109_profile_merge=r109_profile_enqueue=r109_profile_wait=0;
    if(ok&&r90_stream&&r81_live&&r109_mode==2&&r78_mode==2){
        LightEvent_Init(&r109_work_event,RESET_ONESHOT);LightEvent_Init(&r109_space_event,RESET_ONESHOT);
        r109_init();
        merger=threadCreate(r109_worker,NULL,16*1024,0x31,0,false);
        r109_async=!!merger;
        app_log("r109 merger requested=1 actual=%d",r109_async);
    }
    r69_cpu_start=svcGetSystemTick();
    r108_count=r108_sum=0;r108_last=(unsigned)osGetTime();memset(r108_hist,0,sizeof r108_hist);memset(r108_top,0,sizeof r108_top);
    __atomic_store_n(&r71_cpu_ready,1,__ATOMIC_RELEASE);
    for(unsigned seq=0;(r90_stream||seq<(r73_n?r73_n:36))&&ok;seq++){
        unsigned i=seq;u64 r132_plan=0;
        if(r90_stream){
            u64 plan_start=svcGetSystemTick();
            while(seq>=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE)&&
                  !__atomic_load_n(&r90_eof,__ATOMIC_ACQUIRE)&&
                  !__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE))
                LightEvent_WaitTimeout(&r71_event,10000000);
            r132_plan=svcGetSystemTick()-plan_start;r96_plan_wait+=r132_plan;
            if(__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE)){ok=0;break;}
            if(seq>=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE))break;
            i=r93_input_order[seq%R93_SLOTS];
            if(i>=180||__atomic_load_n(&r93_serial[i],__ATOMIC_ACQUIRE)!=seq+1){R120_FAULT("cpu",i,-1);ok=0;break;}
        }
        if(!r90_stream&&r71_disposable[i]&&!r71_targets[i])continue;
        if(r73_mode==2){
            if(__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE)){ok=0;break;}
            r66_hw=NULL;r65_src=&r73_marker;
            if(r81_live&&r71_targets[i]){
                r75_intra=r75_clamp=0;r78_begin();
                if(r78_mode==1)memset(r75_grid,255,480*272*sizeof *r75_grid);
            }
            if(r90_stream)__atomic_store_n(&r105_cpu_serial,seq+1,__ATOMIC_RELEASE);
            r108_parse_sample=r108_geom_sample=0;r108_parse_n=r108_geom_n=0;
            if(r132_mode){r132_mv_ticks=0;r132_mv_n=0;}
            u64 r99_t=svcGetSystemTick(),r99_wait=r71_wait_ticks;
            r156_row *tr=r156_at(r90_stream?seq+1:0);
            if(tr)tr->cpu_begin=r156_stamp();
            struct r114_row *trace=r114_record(r90_stream?seq+1:0);
            if(trace&&r71_targets[i])trace->cpu=r99_t;
            struct r118_row *r118=r118_row(seq+1);
            u64 r118_expand=r67_expand_ticks;unsigned r118_blocks=r67_blocks;
            if(r118)r118->cpu_begin=r99_t;
            ok=r63_cpu(i);if(!ok)R120_FAULT("cpu",i,-1);
            if(r118){
                r118->cpu_end=svcGetSystemTick();r118->cpu_wait=r71_wait_ticks-r99_wait;
                r118->meta_expand_ticks=r67_expand_ticks-r118_expand;r118->meta_blocks=r67_blocks-r118_blocks;
                r118->parse_sample_ticks=r108_parse_sample;r118->geom_sample_ticks=r108_geom_sample;
                r118->parse_samples=r108_parse_n;r118->geom_samples=r108_geom_n;
            }
            if(r81_live&&r71_targets[i]){
                int drained=r109_finish();if(!drained)R120_FAULT("cpu-merger",i,-1);ok=ok&&drained;
                if(ok&&r90_stream&&r109_mode){
                    r109_profile_n++;r109_profile_rows+=r109_rows;
                    r109_profile_merge+=r109_merge_ticks;r109_profile_enqueue+=r109_enqueue_ticks;r109_profile_wait+=r109_wait_ticks;
                    if(r109_peak>r109_profile_peak)r109_profile_peak=r109_peak;
                }
            }
            if(tr){tr->cpu_end=r156_stamp();tr->cpu_wait=r156_delta(r71_wait_ticks-r99_wait);tr->cpu_ok=!!ok;}
            unsigned r108_target_us=0,r108_wait_us=0;
            if(ok&&r90_stream&&r151_collect&&!r71_targets[i]&&!(r149_enabled&&r149_nodes[i].exact)){
                u64 dt=svcGetSystemTick()-r99_t,wait=r71_wait_ticks-r99_wait;
                r151_observe(&r151_costs,R151_CPU_OTHER,r63_len[i],(unsigned)(r63_ms(dt>wait?dt-wait:0)*1000.0));
            }
            if(ok&&r90_stream&&r71_targets[i]){
                u64 dt=svcGetSystemTick()-r99_t,wait=r71_wait_ticks-r99_wait;
                unsigned us=(unsigned)(r63_ms(dt>wait?dt-wait:0)*1000.0);
                r108_target_us=us;r108_wait_us=(unsigned)(r63_ms(wait)*1000.0);
                if(r151_collect)r151_observe(&r151_costs,r149_enabled&&r149_targets[i]?R151_CPU_EXACT:R151_CPU_SPATIAL,r63_len[i],us);
                unsigned old=__atomic_load_n(&r99_cpu_us,__ATOMIC_RELAXED);
                __atomic_store_n(&r99_cpu_us,r99_ewma(old,us,20000,200000),__ATOMIC_RELEASE);
                __atomic_add_fetch(&r99_cpu_done,1,__ATOMIC_RELEASE);
                __atomic_store_n(&r105_cost[2],r99_ewma(__atomic_load_n(&r105_cost[2],__ATOMIC_RELAXED),us,20000,200000),__ATOMIC_RELEASE);
                __atomic_store_n(&r105_meta_ms[i],(unsigned)r63_ms(wait),__ATOMIC_RELEASE);
            }
            if(ok&&r81_live&&r71_targets[i]){
                u64 pub=svcGetSystemTick();ok=r81_publish(i);
                if(tr){tr->cpu_pub=r156_stamp();tr->cpu_ok=!!ok;}
                if(trace&&ok)trace->geom=svcGetSystemTick();
                if(ok&&r90_stream&&(r132_mode||r144_arm))
                    r132_picture(seq+1,r88_pts[i],r63_len[i],r108_target_us,r108_wait_us,(unsigned)(r63_ms(svcGetSystemTick()-pub)*1000),
                        r108_parse_sample,r108_parse_n,r108_geom_sample,r108_geom_n,r67_expand_ticks-r118_expand,r67_blocks-r118_blocks,r132_plan);
                if(ok&&r90_stream&&vp_r108_enable&&r108_target_us)
                    r108_tail_add((r108_tail){seq+1,r108_target_us,r108_wait_us,(unsigned)(r63_ms(svcGetSystemTick()-pub)*1000),
                        (unsigned)(r63_ms(r108_parse_sample)*1000),(unsigned)(r63_ms(r108_geom_sample)*1000),r108_parse_n,r108_geom_n,r63_len[i],r88_pts[i],
                        (unsigned)(r63_ms(r109_merge_ticks)*1000),(unsigned)(r63_ms(r109_enqueue_ticks)*1000),
                        (unsigned)(r63_ms(r109_wait_ticks)*1000),r109_rows});
            }
            if(r90_stream)__atomic_store_n(&r90_cpu_cursor,seq+1,__ATOMIC_RELEASE);
            continue;
        }
        /* A target is ready after all preceding AUs have been handled.
         * Reference data is immutable and copied before its publication. */
        u64 t=svcGetSystemTick();
        while(!r71_disposable[i]&&!__atomic_load_n(&r71_captured[i],__ATOMIC_ACQUIRE)&&
              !__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE)){
            LightEvent_WaitTimeout(&r71_event,10000000);
            if(r63_ms(svcGetSystemTick()-t)>5000){ok=0;break;}
        }
        r71_wait_ticks+=svcGetSystemTick()-t;
        if(!ok||__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE)){ok=0;break;}
        if(!r71_disposable[i]&&(!r69_packed[i]||!r71_captured[i])){ok=0;break;}
        r66_hw=r65_src=r69_packed[i];
        ok=r63_cpu(i);if(!ok)R120_FAULT("cpu",i,-1);
    }
    if(r90_stream){
        while(ok&&!__atomic_load_n(&r90_eof,__ATOMIC_ACQUIRE)&&!__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE))
            LightEvent_WaitTimeout(&r71_event,10000000);
        if(__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE))ok=0;
    }
    if(ok)ok=avcodec_send_packet(r63_sw,NULL)>=0&&r63_receive();
    r69_cpu_end=svcGetSystemTick();
    unsigned refs=r73_n?r73_refs:23;
    ok=ok&&r63_refs==refs&&r63_targets==(unsigned)r71_count&&
       r63_output==refs+r71_count+r94_headers&&r66_bypassed+(r149_enabled?r149_done_refs:0)==refs&&
       r69_total_mbs==8160u*r71_count&&!r69_digest_bad;
    if(r90_stream){
        ok=ok&&r63_output==__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE);
        app_log("r94 CPU header-only=%u ms=%.3f total_output=%u",r94_headers,r63_ms(r94_header_ticks),r63_output);
        app_log("r95 CPU pixels shared=%d calls=%u aliases=%u backing_requests_KiB=%lu total_requests_KiB=%lu failures=%u geometry=%08lx",
            r95_shared_enabled,r95_cpu_pixels.calls,r95_cpu_pixels.aliases,(unsigned long)(r95_cpu_pixels.backing>>10),
            (unsigned long)(r95_cpu_pixels.requested>>10),r95_cpu_pixels.failures,(unsigned long)r95_geometry_hash);
        r95_diag_report();
        if(vp_r108_enable)r108_tail_flush();
        app_log("r106 CABAC mode=%d verify=%d pictures=%u mbs=%u cavlc=%u syntax=%08lx types=%u/%u/%u/%u clear_ms=%.3f parse_ms=%.3f geometry_ms=%.3f",
            r106_mode,r106_verify,r106_pictures,r106_mbs,r106_cavlc_pictures,(unsigned long)r106_verify_hash,
            r106_types[0],r106_types[1],r106_types[2],r106_types[3],r63_ms(r106_clear_ticks),r63_ms(r106_parse_ticks),r63_ms(r106_geom_ticks));
        if(r118_active)app_log("r118 metadata sparse=%d blocks=%u full=%u expansion_ms=%.3f inactive_bytes=%llu poison=%d",
            r118_meta_sparse,r67_blocks,r67_full,r63_ms(r67_expand_ticks),(unsigned long long)r118_meta_inactive_bytes,r118_meta_sparse&&r106_verify);
        app_log("r96 CPU plan_wait_ms=%.3f meta_wait_ms=%.3f target_compute_ms=%.3f",r63_ms(r96_plan_wait),r63_ms(r71_wait_ticks),r63_ms(r63_target_ticks>=r71_wait_ticks?r63_target_ticks-r71_wait_ticks:0));
    }
    if(merger){
        r109_stop();
        if(threadJoin(merger,5000000000LL)!=0){svcExitProcess();for(;;)svcSleepThread(1000000000LL);}
        threadFree(merger);r109_async=0;
    }
    if(r90_stream&&r109_mode)app_log("r109 rows mode=%d pictures=%u rows=%u merge_ms=%.3f enqueue_ms=%.3f wait_ms=%.3f peak=%u",r109_mode,
        r109_profile_n,r109_profile_rows,r63_ms(r109_profile_merge),r63_ms(r109_profile_enqueue),r63_ms(r109_profile_wait),r109_profile_peak);
    if(r71_verify)ok=ok&&r69_digest_count==(unsigned)r71_count;
    if(r133_mode){
        /* Exact-only mode need not manufacture a compact use. Every
         * actual compact call retains its strict validity check. */
        ok=ok&&!r133_bad&&((r133_frames&&r133_direct)||(r149_enabled&&r149_done_targets));
        if(r149_enabled&&ok)ok=r149_done_refs==r149_committed_refs&&r149_done_targets==r149_assigned_targets;
        if(r140_long_active)r140_epoch_note(r133_frames,r133_direct,r133_bad,r133_ticks,r133_avoided);
        app_log("r133 compact mode=%d frames=%u direct=%u mismatch=%u projection_ms=%.3f sparse_table_bytes_avoided=%llu pool_KiB=%u pass=%d",
            r133_mode,r133_frames,r133_direct,r133_bad,r63_ms(r133_ticks),
            (unsigned long long)r133_avoided,180u*8160u/1024u,ok);
    }
    r69_worker_ok=ok;
    app_log("r71 CPU pass=%d count=%d verify=%d refs=%u targets=%u emitted=%u mbs=%u digest_bad=%u ref_ms=%.3f target_ms=%.3f wait_ms=%.3f wall_ms=%.3f intra=%u",
        ok,r71_count,r71_verify,r63_refs,r63_targets,r63_output,r69_total_mbs,r69_digest_bad,
        r63_ms(r63_ref_ticks),r63_ms(r63_target_ticks),r63_ms(r71_wait_ticks),
        r63_ms(r69_cpu_end-r69_cpu_start),r69_total_intra);
    if(r113_test&&r90_stream){
        struct r113_stat a=r113_stat;
        app_log("r113 stats reads=%u blocked=%u early=%u tails=%u submit_pop=%.3f pop_pub=%.3f wake=%.3f tail=%.3f wait=%.3f",
            a.reads,a.blocked,a.early,a.tails,r63_ms(a.submit_pop),r63_ms(a.pop_pub),r63_ms(a.wake),r63_ms(a.tail),r63_ms(a.wait));
    }
    r63_cpu_close();r67_reset();r69_mode=r65_suite=r65_fused=r66_bypass=r67_variant=0;
    r66_hw=r65_src=NULL;
    if(!ok){R120_FAULT("cpu",180,-1);__atomic_store_n(&r71_abort,1,__ATOMIC_RELEASE);}
}
/* Memory Remote Lab v0.3's physically qualified 32B LDM/STM kernel.
 * Only use for non-overlapping owned snapshot buffers, word alignment and
 * exact multiples of 32; ordinary playback retains libc. */
static void r118_copy(void *dst,const void *src,unsigned bytes){
    if(!r118_active||(r118_mode!=4&&r118_mode!=6)){memcpy(dst,src,bytes);return;}
    if(((uintptr_t)dst|(uintptr_t)src|bytes)&3u || (bytes&31u)){
        r118_copy_fallback++;memcpy(dst,src,bytes);return;
    }
    const u32 *s=src;u32 *d=dst;unsigned n=bytes/32;
    while(n--)asm volatile("ldmia %0!, {r4-r11}\n\tstmia %1!, {r4-r11}":"+r"(s),"+r"(d)::"r4","r5","r6","r7","r8","r9","r10","r11","memory");
    r118_copy_fast++;
}
enum { R121_BYTES=8160u*64, R121_MAX=28 };
unsigned vp_r121_requested;
static LightLock r121_lock;
static u8 *r121_base;
static unsigned r121_capacity,r121_owner[R121_MAX],r121_serial[R121_MAX],r121_index[180];
static struct {unsigned used,peak,acquire,release,recycle,exhaust,bad,teardown;} r121_stats;
static unsigned r121_ever[R121_MAX];
/* Allocate before demux/network churn. No dynamic fallback in a live epoch. */
int hy121_prepare(size_t free_heap,int strict){
    if(!vp_r121_requested)return 1;
    if(r121_base)return 0;
    LightLock_Init(&r121_lock);
    memset(&r121_stats,0,sizeof r121_stats);memset(r121_ever,0,sizeof r121_ever);
    memset(r121_owner,0,sizeof r121_owner);memset(r121_serial,0,sizeof r121_serial);
    memset(r121_index,0,sizeof r121_index);
    for(unsigned n=vp_r121_requested;n>=24;n-=4){
        if(free_heap>=n*(size_t)R121_BYTES+64u*1024*1024)
            r121_base=malloc(n*(size_t)R121_BYTES);
        if(r121_base){
            r121_capacity=n;
            app_log("r121 pool requested=%u actual=%u bytes=%lu initial_heap=%lu",vp_r121_requested,n,(unsigned long)(n*(size_t)R121_BYTES),(unsigned long)free_heap);
            return 1;
        }
        app_log("r121 setup reject capacity=%u heap=%lu",n,(unsigned long)free_heap);
        if(strict)break;
    }
    app_log("r121 setup failed requested=%u",vp_r121_requested);return 0;
}
unsigned hy121_capacity(void){return r121_capacity;}
static int r121_valid_locked(unsigned id){
    if(id>=180||!r121_index[id]||r121_index[id]>r121_capacity)return 0;
    unsigned k=r121_index[id]-1;
    return r121_owner[k]==id+1&&r121_serial[k]==r93_serial[id]&&
        r69_packed[id]==r121_base+k*R121_BYTES;
}
static u8 *r121_acquire(unsigned id){
    LightLock_Lock(&r121_lock);
    u8 *p=NULL;
    if(id>=180||!r93_serial[id]||r121_index[id]||r69_packed[id])r121_stats.bad++;
    else{
        unsigned k=0;while(k<r121_capacity&&r121_owner[k])k++;
        if(k==r121_capacity)r121_stats.exhaust++;
        else{
            r121_owner[k]=id+1;r121_serial[k]=r93_serial[id];r121_index[id]=k+1;
            p=r121_base+k*R121_BYTES;r69_packed[id]=p;
            r121_stats.acquire++;r121_stats.recycle+=!!r121_ever[k];r121_ever[k]=1;
            if(++r121_stats.used>r121_stats.peak)r121_stats.peak=r121_stats.used;
        }
    }
    unsigned used=r121_stats.used,bad=r121_stats.bad,exhaust=r121_stats.exhaust;
    LightLock_Unlock(&r121_lock);
    if(!p)app_log("r121 acquire failed id=%u serial=%u used=%u cap=%u bad=%u exhausted=%u",id,id<180?r93_serial[id]:0,used,r121_capacity,bad,exhaust);
    return p;
}
static int r121_validate(unsigned id){
    if(!r121_base||!r90_stream)return 1;
    LightLock_Lock(&r121_lock);int ok=r121_valid_locked(id);
    if(!ok)r121_stats.bad++;
    LightLock_Unlock(&r121_lock);
    return ok;
}
static int r121_release(unsigned id,int teardown){
    if(!r121_base||!r90_stream){free(r69_packed[id]);r69_packed[id]=NULL;return 1;}
    LightLock_Lock(&r121_lock);
    int ok=r121_valid_locked(id)&&(teardown||!r115_pending_serial[id]);
    if(ok){
        unsigned k=r121_index[id]-1;
        r69_packed[id]=NULL;r121_index[id]=0;r121_owner[k]=r121_serial[k]=0;
        r121_stats.used--;r121_stats.release++;r121_stats.teardown+=!!teardown;
    }else r121_stats.bad++;
    LightLock_Unlock(&r121_lock);
    if(!ok){app_log("r121 invalid release id=%u teardown=%d",id,teardown);R120_FAULT("metadata-pool",id,-1);__atomic_store_n(&r71_abort,1,__ATOMIC_RELEASE);LightEvent_Signal(&r71_event);}
    return ok;
}
void hy121_report(const char *phase){
    if(!r121_base)return;
    LightLock_Lock(&r121_lock);typeof(r121_stats) s=r121_stats;LightLock_Unlock(&r121_lock);
    app_log("r121 pool %s cap=%u used=%u peak=%u acquire=%u release=%u recycle=%u exhaust=%u bad=%u teardown=%u",
        phase,r121_capacity,s.used,s.peak,s.acquire,s.release,s.recycle,s.exhaust,s.bad,s.teardown);
}
void hy121_cleanup(void){
    if(!r121_base)return;
    hy121_report("final");
    if(r133_probe==4||r140_long_active||r144_arm||r149_probe||r155_live_active)r138_pool_note((r138_pool){r121_capacity,r121_stats.used,r121_stats.peak,
        r121_stats.acquire,r121_stats.release,r121_stats.recycle,r121_stats.exhaust,r121_stats.bad,r121_stats.teardown});

    if(r121_stats.used||r121_stats.acquire!=r121_stats.release)app_log("r121 pool unbalanced at cleanup");
    free(r121_base);r121_base=NULL;r121_capacity=0;
}
/* Precommitted serial/owner, independent of whether the MVD has
 * reached capture yet. A mistaken consumer must fail before waiting. */
static int r153_skip_raw_owner(unsigned id){
    if(id>=180||!r152_reuse_exact||!r149_enabled||!r90_stream||r73_mode!=2||
       r133_mode!=2||!r148_native||r114_defer)return 0;
    unsigned serial=__atomic_load_n(&r93_serial[id],__ATOMIC_ACQUIRE);
    return r153_capture_allowed(r152_reuse_exact,serial,&r149_nodes[id],r103_unsafe_col[id]);
}
static int r71_capture(u8 *work,unsigned size,u32 bus,unsigned id,unsigned layout){
    if(id>=(r73_n?r73_n:36)||layout!=1||r71_targets[id])return R120_RET("mvd-capture",id,-1,0);
    if(r71_disposable[id]||(r73_mode==2&&!r90_stream&&!r73_needed[id]))return 1;
    if(r90_stream&&r96_selective&&!r90_ref_live[id]&&!r90_last_meta[id]){
        r96_meta_skipped++;return 1;
    }
    /* Skip only raw metadata, never MVD decode/output/texture. Assignment
     * was immutable before this reference could be submitted. Exact CPU
     * parse populates both lists before any later dependent CPU target. */
    if(r153_skip_raw_owner(id)){
        unsigned serial=__atomic_load_n(&r93_serial[id],__ATOMIC_ACQUIRE);
        const unsigned bytes=8160u*64,offset=R63_BYTES;
        u32 base=osConvertVirtToPhys(work);
        if(bus<base||size<offset+bytes||bus-base>size-offset-bytes||
           r69_packed[id]||__atomic_load_n(&r71_captured[id],__ATOMIC_ACQUIRE))
            return R120_RET("r153 exact raw owner",id,-1,0);
        if(r152_skipped_serial[id]!=serial){r152_skipped_serial[id]=serial;r152_raw_skipped++;}
        return 1;
    }
    if(r90_stream&&r96_selective){
        if(r90_last_meta[id])r96_meta_needed++;else r96_meta_conservative++;
    }
    const unsigned mvbytes=8160u*64,offset=R63_BYTES;
    u32 base=osConvertVirtToPhys(work);
    if(bus<base||size<offset+mvbytes||bus-base>size-offset-mvbytes||
       (r73_mode!=2&&!r69_packed[id])||__atomic_load_n(&r71_captured[id],__ATOMIC_ACQUIRE)){
        app_log("r71 raw reference unavailable id=%u bus=%08lx base=%08lx",id,bus,base);return R120_RET("mvd-capture",id,-1,0);
    }
    u64 t=svcGetSystemTick(),stage=t;u8 *src=work+(bus-base)+offset;
    {Result e=svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,mvbytes);if(R_FAILED(e))return R120_RET("mvd-capture",id,e,0);}
    if(r132_mode)r132_cache_note(0,svcGetSystemTick()-stage,mvbytes);
    if(r116_mode){r116_cost[2]+=svcGetSystemTick()-stage;stage=svcGetSystemTick();}
    if(r73_mode==2){
        if(r121_base&&r90_stream){
            if(!r121_acquire(id))return R120_RET("metadata-pool",id,-1,0);
        }else {r69_packed[id]=malloc(mvbytes);if(!r69_packed[id])return R120_RET("mvd-capture",id,-1,0);}
        unsigned live=__atomic_add_fetch(&r73_live_count,1,__ATOMIC_RELAXED);
        if(live>r73_peak)r73_peak=live;
    }
    if(r116_mode){r116_cost[3]+=svcGetSystemTick()-stage;stage=svcGetSystemTick();}
    unsigned prefix=0;
    if(r113_split&&r90_stream&&r73_mode==2&&r67_variant==3){
        prefix=17u*120*64;
        r118_copy(r69_packed[id],src,prefix);
        r113_time[id].publish=svcGetSystemTick();
        __atomic_store_n(&r113_prefix[id],1,__ATOMIC_RELEASE);
        LightEvent_Signal(&r71_event);
    }
    r118_copy(r69_packed[id]+prefix,src+prefix,mvbytes-prefix);
    if(r118_active&&r106_verify&&(r118_mode==4||r118_mode==6)){
        r118_copy_checks++;
        if(memcmp(r69_packed[id],src,mvbytes)){r118_copy_bad++;return R120_RET("mvd-capture",id,-1,0);}
    }
    if(r116_mode){r116_cost[4]+=svcGetSystemTick()-stage;stage=svcGetSystemTick();}
    if(!prefix&&r113_test&&r90_stream)r113_time[id].publish=svcGetSystemTick();
    struct r114_row *trace=r114_record(r90_stream?r93_serial[id]:0);
    if(trace)trace->pub=svcGetSystemTick();
    r71_capture_count++;
    r71_capture_ticks+=svcGetSystemTick()-t;
    __atomic_store_n(&r71_captured[id],1,__ATOMIC_RELEASE);
    LightEvent_Signal(&r71_event);
    if(r116_mode)r116_cost[5]+=svcGetSystemTick()-stage;
    return 1;
}

static int r113_ready(unsigned id){
    return __atomic_load_n(&r71_captured[id],__ATOMIC_ACQUIRE)||
        (r113_split&&__atomic_load_n(&r113_prefix[id],__ATOMIC_ACQUIRE));
}
int r113_wait_tail(unsigned id){
    if(__atomic_load_n(&r71_captured[id],__ATOMIC_ACQUIRE))return 1;
    u64 start=svcGetSystemTick();
    while(!__atomic_load_n(&r71_captured[id],__ATOMIC_ACQUIRE)){
        if(__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE)||r63_ms(svcGetSystemTick()-start)>5000)return 0;
        LightEvent_WaitTimeout(&r71_event,10000000);
    }
    u64 dt=svcGetSystemTick()-start;
    r113_stat.tails++;r113_stat.tail+=dt;r71_wait_ticks+=dt;
    return 1;
}
const uint8_t *r73_wait_meta(unsigned id){
    if(id>=r73_n||(!r90_stream&&!r73_needed[id]))return NULL;
    if(r153_skip_raw_owner(id)){
        __atomic_add_fetch(&r153_unexpected_raw,1,__ATOMIC_RELAXED);
        R120_FAULT("r153 omitted raw consumer",id,-1);return NULL;
    }
    u64 t=svcGetSystemTick();
    struct r114_row *trace=r114_record(r90_stream?__atomic_load_n(&r105_cpu_serial,__ATOMIC_ACQUIRE):0);
    if(trace){trace->ref=r93_serial[id];trace->request=t;}
    __atomic_store_n(&r105_meta_slot,id,__ATOMIC_RELEASE);
    __atomic_store_n(&r104_cpu_waiting,!r113_ready(id),__ATOMIC_RELEASE);
    while(!r113_ready(id)&&
          !__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE)){
        LightEvent_WaitTimeout(&r71_event,10000000);
        if(!r88_live_wait&&r63_ms(svcGetSystemTick()-t)>5000)break;
    }
    __atomic_store_n(&r104_cpu_waiting,0,__ATOMIC_RELEASE);
    r71_wait_ticks+=svcGetSystemTick()-t;
    if(__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE)||
       !r113_ready(id))return NULL;
    if(r113_test&&r90_stream){
        u64 now=svcGetSystemTick();
        struct r113_time a=r113_time[id];
        r113_stat.reads++;
        r113_stat.submit_pop+=a.pop-a.submit;
        r113_stat.pop_pub+=a.publish-a.pop;
        if(t<a.publish){
            r113_stat.blocked++;r113_stat.wake+=now-a.publish;r113_stat.wait+=a.publish-t;
            if(!__atomic_load_n(&r71_captured[id],__ATOMIC_ACQUIRE))r113_stat.early++;
        }
    }
    if(trace)trace->ready=svcGetSystemTick();
    if(!r121_validate(id)){R120_FAULT("metadata-read",id,-1);return NULL;}
    return r69_packed[id];
}
void r73_release_meta(unsigned id){
    if(r90_stream){__atomic_store_n(&r90_meta_used[id],1,__ATOMIC_RELEASE);return;}
    if(r75_mode==2&&!r81_live)return; /* immutable short QA snapshots reused across r78 passes */
    free(r69_packed[id]);r69_packed[id]=NULL;
    __atomic_sub_fetch(&r73_live_count,1,__ATOMIC_RELAXED);
}
static int r73_plan(void){
    r73_mode=1;r69_mode=3;r65_suite=r65_fused=r66_bypass=1;
    r69_reset_counters();
    int ok=r63_cpu_open();u64 t=svcGetSystemTick();
    for(unsigned i=0;i<r73_n&&ok;i++){
        r65_src=&r73_marker;r66_hw=NULL;ok=r63_cpu(i);
    }
    if(ok)ok=avcodec_send_packet(r63_sw,NULL)>=0&&r63_receive();
    ok=ok&&r63_output==r73_n&&r63_refs==r73_refs;
    for(unsigned i=0;i<r73_n&&ok;i++)if(r71_disposable[i]&&r73_col[i]>=i)ok=0;
    app_log("r73 plan pass=%d n=%u refs=%u targets=%u wall_ms=%.3f",ok,r73_n,r63_refs,r63_targets,r63_ms(svcGetSystemTick()-t));
    r63_cpu_close();r67_reset();r73_mode=r69_mode=r65_suite=r65_fused=r66_bypass=r67_variant=0;
    r65_src=r66_hw=NULL;return ok;
}
static void r73_choose(unsigned n,unsigned schedule){
    unsigned eligible=r73_n-r73_refs,k=0;
    memset(r71_targets,0,sizeof r71_targets);memset(r73_needed,0,sizeof r73_needed);
    r73_need_count=0;r71_count=n;r73_schedule=schedule;
    if(schedule==2){
        /* Prefer groups sharing a colocated reference; break ties by
         * earliest target. No change to eligibility or dependency order. */
        while(k<n){
            unsigned best=180,score=0;
            for(unsigned i=0;i<r73_n;i++)if(r71_disposable[i]&&!r71_targets[i]){
                unsigned group=0;
                for(unsigned j=i;j<r73_n;j++)if(r71_disposable[j]&&!r71_targets[j]&&r73_col[j]==r73_col[i])group++;
                if(group>score){best=i;score=group;}
            }
            if(best==180)break;
            for(unsigned j=best;j<r73_n&&k<n;j++)if(r71_disposable[j]&&!r71_targets[j]&&r73_col[j]==r73_col[best]){r71_targets[j]=1;k++;}
        }
    }else for(unsigned i=0;i<r73_n;i++)if(r71_disposable[i]){
        unsigned bias=schedule==1?eligible-1:0;
        r71_targets[i]=((k+1)*n+bias)/eligible!=(k*n+bias)/eligible;k++;
    }
    memset(r73_needed,0,sizeof r73_needed);
    for(unsigned i=0;i<r73_n;i++)if(r71_targets[i]&&!r73_needed[r73_col[i]]){
        r73_needed[r73_col[i]]=1;r73_need_count++;
    }
}
