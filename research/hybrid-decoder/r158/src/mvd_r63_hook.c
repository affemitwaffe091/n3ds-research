/* QA-only FFmpeg macroblock reconstruction hook. ABI must match the
 * installed player/ffmpeg-src library. No change when import is inactive. */
#include "config.h"
#include "libavcodec/h264dec.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "r75_motion.h"
#include "libavcodec/rectangle.h"
#include "r133_packed.h"
#include "r139_packed.h"
#include "r143_projection.h"
#include "r144_projection.h"
#include "r133_spatial.h"
#include "r149_plan.h"
#include "r149_entropy.h"
#include "r152_picture.h"
#include "r153_capture.h"
extern uint64_t svcGetSystemTick(void);
const uint8_t *r63_import;
unsigned r63_import_mbs,r63_import_error;
int r65_fused,r65_profile;
int r66_bypass;
const uint8_t *r66_hw;
unsigned r66_bypassed,r66_spatial_checked;
uint64_t r66_state_ticks;
uint64_t r65_entropy,r65_recon,r65_copy,r65_calls,r65_recon_calls;
/* 1 = exact control with syntax digest, 2 = entropy-only with digest,
 * 3 = entropy-only timed. Never enabled during normal playback. */
int r69_mode;
int r149_enabled,r149_ref_current,r149_target_current,r150_discard_exact,r152_reuse_exact;
int r74_flags; /* bit0 narrow clear, bit1 no MB timers; QA only */
extern AVCodecContext *r95_cpu_ctx;
int r106_mode,r106_verify,r110_mode;
extern int vp_r108_enable;
uint64_t r108_parse_sample,r108_geom_sample;
unsigned r108_parse_n,r108_geom_n;

static int r106_active;
uint32_t r106_cabac_hash,r106_verify_hash;
unsigned r106_pictures,r106_mbs,r106_cavlc_pictures,r106_types[4];
uint64_t r106_clear_ticks,r106_parse_ticks,r106_geom_ticks;
int r106_discard_mb_cabac(const H264Context*,H264SliceContext*);
int r106_special_mb_cabac(const H264Context*,H264SliceContext*);
int r106_clz_mb_cabac(const H264Context*,H264SliceContext*);
int r106_pred_mb_cabac(const H264Context*,H264SliceContext*);
int r106_bypass_mb_cabac(const H264Context*,H264SliceContext*);
void r106_reset(void){
    r106_active=0;r106_pictures=r106_mbs=r106_cavlc_pictures=0;
    memset(r106_types,0,sizeof r106_types);
    r106_clear_ticks=r106_parse_ticks=r106_geom_ticks=0;
    r106_verify_hash=2166136261u;
}
int r73_mode; /* 1 header plan, 2 live split, 3 exact oracle */
int r75_mode;
r75_key *r75_grid;
r75_rect *r75_rects;
int r78_mode;
unsigned r78_nrect,r78_native,r78_complex,r78_keys;
/* Four horizontal span lists for the current macroblock row and two
 * index lists for vertical continuation. No full-resolution motion grid.
 * Capacity is bounded by the maximum 480 distinct cells in one row. */
typedef struct {r75_key k;uint16_t x,w;} r78_span;
static r78_span r78_rows[4][480];
static unsigned r78_len[4],r78_prev[480],r78_cur[480],r78_prev_n;
static unsigned r78_mb;
int r109_mode=1,r109_async;
unsigned r109_offset,r109_rows,r109_peak,r109_enqueued,r109_consumed;
uint64_t r109_merge_ticks,r109_enqueue_ticks,r109_wait_ticks;
static unsigned r109_head,r109_tail,r109_quit,r109_error;
enum {R109_QUEUE=4};
typedef struct {unsigned y,len[4];r78_span spans[4][480];} r109_row;
static r109_row r109_queue[R109_QUEUE];
extern void r109_work_signal(void),r109_space_signal(void),r109_work_wait(void),r109_space_wait(void);
void r109_init(void){r109_head=r109_tail=r109_quit=r109_error=0;}
void r109_stop(void){__atomic_store_n(&r109_quit,1,__ATOMIC_RELEASE);r109_work_signal();}
int r109_finish(void){
    if(r109_async){
        uint64_t t=svcGetSystemTick();
        while(__atomic_load_n(&r109_head,__ATOMIC_ACQUIRE)!=__atomic_load_n(&r109_tail,__ATOMIC_ACQUIRE))
            r109_space_wait();
        r109_wait_ticks+=svcGetSystemTick()-t;
        return !__atomic_load_n(&r109_error,__ATOMIC_ACQUIRE);
    }
    return 1;
}

static int16_t r78_ref[2][32];
static uint8_t r78_weight[32][32],r78_weight_clamp[32][32];
static int r78_eq(const r75_key *a,const r75_key *b){
    uint32_t x[3],y[3];memcpy(x,a,12);memcpy(y,b,12);
    return x[0]==y[0]&&x[1]==y[1]&&x[2]==y[2];
}
_Static_assert(sizeof(r75_key)==12,"prediction key");
void r78_begin(void){
    memset(r78_len,0,sizeof r78_len);
    r78_mb=r78_prev_n=r78_nrect=r78_native=r78_complex=r78_keys=0;
    r109_offset=(r109_offset+17)&63;r109_rows=r109_peak=r109_enqueued=r109_consumed=0;
    r109_merge_ticks=r109_enqueue_ticks=r109_wait_ticks=0;
}
static int r78_append(unsigned row,unsigned x,unsigned w,r75_key k){
    unsigned n=r78_len[row];
    r78_span *s=r78_rows[row];
    if(n&&s[n-1].x+s[n-1].w!=x)return 0;
    if(!n&&x)return 0;
    if(n&&r78_eq(&s[n-1].k,&k)){s[n-1].w+=w;return 1;}
    if(n>=480)return 0;
    s[n]=(r78_span){k,x,w};r78_len[row]++;return 1;
}
static int r109_merge(const r78_span rows[4][480],const unsigned len[4],unsigned y){
    for(unsigned row=0;row<4;row++){
        unsigned n=len[row],j=0;
        if(!n||rows[row][n-1].x+rows[row][n-1].w!=480)return 0;
        for(unsigned i=0;i<n;i++){
            const r78_span *s=&rows[row][i];
            while(j<r78_prev_n&&r75_rects[r78_prev[j]].x<s->x)j++;
            unsigned idx=r78_nrect;
            if(j<r78_prev_n){
                r75_rect *r=&r75_rects[r78_prev[j]];
                if(r->x==s->x&&r->w==s->w&&r78_eq(&r->k,&s->k)){
                    idx=r78_prev[j];r->h++;
                }
            }
            if(idx==r78_nrect){
                if(idx>=R75_MAXRECT)return 0;
                r75_rects[idx]=(r75_rect){s->k,s->x,y+row,s->w,1};r78_nrect++;
            }
            r78_cur[i]=idx;
        }
        memcpy(r78_prev,r78_cur,n*sizeof *r78_prev);
        r78_prev_n=n;
    }
    return 1;
}
void r109_worker(void *arg){
    (void)arg;
    for(;;){
        unsigned head=__atomic_load_n(&r109_head,__ATOMIC_RELAXED);
        if(head==__atomic_load_n(&r109_tail,__ATOMIC_ACQUIRE)){
            if(__atomic_load_n(&r109_quit,__ATOMIC_ACQUIRE))break;
            r109_work_wait();continue;
        }
        r109_row *q=&r109_queue[head%R109_QUEUE];
        uint64_t t=svcGetSystemTick();
        if(!__atomic_load_n(&r109_error,__ATOMIC_RELAXED)&&!r109_merge(q->spans,q->len,q->y))
            __atomic_store_n(&r109_error,1,__ATOMIC_RELEASE);
        r109_merge_ticks+=svcGetSystemTick()-t;r109_consumed++;
        __atomic_store_n(&r109_head,head+1,__ATOMIC_RELEASE);r109_space_signal();
    }
}
static int r78_flush(unsigned y){
    if(r109_mode&&vp_r108_enable)r109_rows++;
    if(r109_async){
        unsigned tail=__atomic_load_n(&r109_tail,__ATOMIC_RELAXED),head;
        uint64_t t=svcGetSystemTick();
        while(tail-(head=__atomic_load_n(&r109_head,__ATOMIC_ACQUIRE))>=R109_QUEUE)
            r109_space_wait();
        r109_wait_ticks+=svcGetSystemTick()-t;
        if(__atomic_load_n(&r109_error,__ATOMIC_ACQUIRE))return 0;
        t=svcGetSystemTick();
        r109_row *q=&r109_queue[tail%R109_QUEUE];q->y=y;
        for(unsigned j=0;j<4;j++){
            q->len[j]=r78_len[j];
            memcpy(q->spans[j],r78_rows[j],r78_len[j]*sizeof(r78_span));
            r78_len[j]=0;
        }
        r109_enqueued++;if(tail-head+1>r109_peak)r109_peak=tail-head+1;
        r109_enqueue_ticks+=svcGetSystemTick()-t;
        __atomic_store_n(&r109_tail,tail+1,__ATOMIC_RELEASE);r109_work_signal();
        return 1;
    }
    uint64_t t=r109_mode&&vp_r108_enable?svcGetSystemTick():0;
    int ok=r109_merge(r78_rows,r78_len,y);
    memset(r78_len,0,sizeof r78_len);
    if(t)r109_merge_ticks+=svcGetSystemTick()-t;
    return ok;
}
unsigned r75_refs_for[180][180],r75_intra,r75_clamp;
extern int r93_slot_for_pts(int64_t pts);
extern int r93_before(unsigned a,unsigned b);
static int r75_refid(const H264SliceContext *sl,unsigned l,int idx){
    if(idx<0||idx>=sl->ref_count[l])return -1;
    const H264Picture *p=sl->ref_list[l][idx].parent;
    if(!p||!p->f)return -1;
    return r93_slot_for_pts(p->f->pts);
}
static int r78_slice(const H264SliceContext *sl){
    if(sl->pwt.use_weight==1||sl->ref_count[0]>32||sl->ref_count[1]>32)return 0;
    memset(r78_ref,-1,sizeof r78_ref);
    for(unsigned l=0;l<2;l++)for(unsigned j=0;j<sl->ref_count[l];j++){
        int id=r75_refid(sl,l,j);if(id<0)return 0;r78_ref[l][j]=id;
    }
    for(unsigned i=0;i<sl->ref_count[0];i++)for(unsigned j=0;j<sl->ref_count[1];j++){
        int w=sl->pwt.use_weight==2?sl->pwt.implicit_weight[i][j][0]:32;
        if(sl->pwt.use_weight==2&&w!=sl->pwt.implicit_weight[i][j][1])return 0;
        r78_weight_clamp[i][j]=w<0||w>64;
        r78_weight[i][j]=w<0?0:w>64?64:w;
    }
    return 1;
}
static int r78_key(const H264SliceContext *sl,unsigned type,unsigned x,unsigned y,r75_key *out,unsigned cells){
    /* 4x4 raster position -> FFmpeg scan8 position. */
    unsigned j=(y/2)*8+(x/2)*4+(y%2)*2+x%2,i=scan8[j];
    int ref[2]={-1,-1},id[2]={-1,-1};r75_key k={0};
    for(unsigned l=0;l<2;l++)if(USES_LIST(type,l)){
        ref[l]=sl->ref_cache[l][i];
        if(ref[l]>=0){
            if(ref[l]>=32||(id[l]=r78_ref[l][ref[l]])<0)return 0;
            k.dx[l]=sl->mv_cache[l][i][0];k.dy[l]=sl->mv_cache[l][i][1];
        }
    }
    if(id[0]<0&&id[1]<0)return 0;
    if(id[0]<0){k.a=k.b=id[1];k.dx[0]=k.dx[1];k.dy[0]=k.dy[1];k.w=64;}
    else if(id[1]<0){k.a=k.b=id[0];k.dx[1]=k.dx[0];k.dy[1]=k.dy[0];k.w=64;}
    else{k.a=id[0];k.b=id[1];k.w=r78_weight[ref[0]][ref[1]];r75_clamp+=cells*r78_weight_clamp[ref[0]][ref[1]];}
    *out=k;r78_keys++;return 1;
}
#include "r132.h"
static int r132_mv_sample;
static int r78_part(const H264SliceContext *sl,unsigned type,unsigned x,unsigned y,unsigned w,unsigned h){
    r75_key k;
    uint64_t t=r132_mv_sample?svcGetSystemTick():0;
    int ok=r78_key(sl,type,x,y,&k,w*h);
    if(t){r132_mv_ticks+=svcGetSystemTick()-t;r132_mv_n++;}
    if(!ok)return 0;
    for(unsigned r=y;r<y+h;r++)if(!r78_append(r,sl->mb_x*4+x,w,k))return 0;
    return 1;
}
static int r78_record(const H264Context *h,H264SliceContext *sl){
    unsigned x=sl->mb_x,y=sl->mb_y;
    if(x>=120||y>=68||r78_mb!=y*120+x||!r75_rects)return 0;
    unsigned type=h->cur_pic.mb_type[sl->mb_xy];
    if(IS_INTRA(type)){
        int id=r78_ref[1][0];if(id<0)return 0;
        r75_key k={.a=id,.b=id,.w=64};
        for(unsigned r=0;r<4;r++)if(!r78_append(r,x*4,4,k))return 0;
        r75_intra++;r78_native++;r78_keys++;
    }else if(IS_16X16(type)){
        /* Spatial-direct 16x16: FFmpeg fills the entire 4x4 MV/ref cache
         * uniformly, including the col-zero shortcut. */
        if(!r78_part(sl,type,0,0,4,4))return 0;
        r78_native++;
    }else if(!IS_DIRECT(type)&&IS_16X8(type)){
        if(!r78_part(sl,type,0,0,4,2)||!r78_part(sl,type,0,2,4,2))return 0;
        r78_native++;
    }else if(!IS_DIRECT(type)&&IS_8X16(type)){
        if(!r78_part(sl,type,0,0,2,4)||!r78_part(sl,type,2,0,2,4))return 0;
        r78_native++;
    }else if(IS_8X8(type)||IS_DIRECT(type)){
        /* A direct 16x8/8x16 may still have different col-zero results
         * per 8x8. Never merge those halves by their MB type alone.
         * For actual B8x8, respect the decoded subpartition shapes.
         * The enclosing execute_slices guard requires spatial direct,
         * progressive frames and direct_8x8_inference_flag. */
        for(unsigned y8=0;y8<2;y8++)for(unsigned x8=0;x8<2;x8++){
            unsigned q=x8+2*y8,x=x8*2,y=y8*2;
            unsigned sub=IS_8X8(type)?sl->sub_mb_type[q]:MB_TYPE_DIRECT2;
            if(IS_DIRECT(sub)||IS_SUB_8X8(sub)){
                if(!r78_part(sl,type,x,y,2,2))return 0;
            }else if(IS_SUB_8X4(sub)){
                if(!r78_part(sl,type,x,y,2,1)||!r78_part(sl,type,x,y+1,2,1))return 0;
            }else if(IS_SUB_4X8(sub)){
                if(!r78_part(sl,type,x,y,1,2)||!r78_part(sl,type,x+1,y,1,2))return 0;
            }else{
                for(unsigned r=0;r<2;r++)for(unsigned c=0;c<2;c++)
                    if(!r78_part(sl,type,x+c,y+r,1,1))return 0;
            }
        }
        r78_native++;
    }else{
        /* Unknown shapes retain the complete scan-cache fallback. */
        for(unsigned r=0;r<4;r++)for(unsigned q=0;q<4;q++)
            if(!r78_part(sl,type,q,r,1,1))return 0;
        r78_complex++;
    }
    r78_mb++;
    return x!=119||r78_flush(y*4);
}
static void r75_record(const H264Context *h,H264SliceContext *sl){
    if(!r75_grid||sl->mb_x<0||sl->mb_x>=120||sl->mb_y<0||sl->mb_y>=68||sl->pwt.use_weight==1){
        r63_import_error=1;return;
    }
    unsigned type=h->cur_pic.mb_type[sl->mb_xy];
    static const unsigned order[16]={0,1,4,5,2,3,6,7,8,9,12,13,10,11,14,15};
    if(IS_INTRA(type)){
        int id=r75_refid(sl,1,0);if(id<0){r63_import_error=1;return;}
        r75_key k={.a=id,.b=id,.w=64};
        for(unsigned y=0;y<4;y++)for(unsigned x=0;x<4;x++)r75_grid[(sl->mb_y*4+y)*480+sl->mb_x*4+x]=k;
        r75_intra++;return;
    }
    for(unsigned j=0;j<16;j++){
        unsigned q=order[j],i=scan8[j];
        int ref[2]={-1,-1},id[2]={-1,-1};
        r75_key k={0};
        for(unsigned l=0;l<2;l++)if(USES_LIST(type,l)){
            ref[l]=sl->ref_cache[l][i];
            if(ref[l]>=0){
                id[l]=r75_refid(sl,l,ref[l]);
                if(id[l]<0){r63_import_error=1;return;}
                k.dx[l]=sl->mv_cache[l][i][0];k.dy[l]=sl->mv_cache[l][i][1];
            }
        }
        if(id[0]<0&&id[1]<0){r63_import_error=1;return;}
        if(id[0]<0){k.a=k.b=id[1];k.dx[0]=k.dx[1];k.dy[0]=k.dy[1];k.w=64;}
        else if(id[1]<0){k.a=k.b=id[0];k.dx[1]=k.dx[0];k.dy[1]=k.dy[0];k.w=64;}
        else{
            k.a=id[0];k.b=id[1];
            int w=sl->pwt.use_weight==2?sl->pwt.implicit_weight[ref[0]][ref[1]][sl->mb_y&1]:32;
            if(w<0||w>64)r75_clamp++;
            k.w=w<0?0:w>64?64:w;
        }
        r75_grid[(sl->mb_y*4+q/4)*480+sl->mb_x*4+q%4]=k;
    }
}
extern int r73_dependency(unsigned id,unsigned col);
extern int r73_needed_id(unsigned id);
extern const uint8_t *r73_wait_meta(unsigned id);
extern int r113_wait_tail(unsigned id);
extern void r73_release_meta(unsigned id);
uint32_t r69_digest[3];
unsigned r69_mbs,r69_intra;
uint64_t r69_digest_ticks;
static uint32_t r69_mix(uint32_t h,const void *ptr,unsigned n){
    const uint8_t *p=ptr;
    for(unsigned i=0;i<n;i+=4){uint32_t v=0;memcpy(&v,p+i,n-i<4?n-i:4);h=(h^v)*16777619u;}
    return h;
}
static void r69_record(const H264Context *h,H264SliceContext *sl){
    const unsigned mb=sl->mb_xy;
    unsigned type=h->cur_pic.mb_type[mb];
    r69_mbs++;r69_intra+=!!IS_INTRA(type);
    if(IS_INTRA_PCM(type))r63_import_error=1;
    if(r69_mode==3&&!(r106_active&&r106_verify))return;
    uint64_t t=svcGetSystemTick();
    uint32_t a=r69_digest[0],b=r69_digest[1],v=r69_digest[2];
    a=r69_mix(a,&type,sizeof type);
    a=r69_mix(a,&h->cur_pic.qscale_table[mb],1);
    a=r69_mix(a,&h->cbp_table[mb],sizeof h->cbp_table[mb]);
    if(r106_active&&r106_verify){
        b=r69_mix(b,h->non_zero_count[mb],48);
        unsigned type_class=IS_SKIP(type)?0:IS_INTRA(type)?1:sl->cbp?2:3;
        r106_types[type_class]++;
    }else{
        b=r69_mix(b,sl->mb,sizeof sl->mb);
        b=r69_mix(b,sl->mb_luma_dc,sizeof sl->mb_luma_dc);
    }
    if(IS_INTRA(type)){
        v=r69_mix(v,&sl->chroma_pred_mode,sizeof sl->chroma_pred_mode);
        if(IS_INTRA16x16(type))v=r69_mix(v,&sl->intra16x16_pred_mode,sizeof sl->intra16x16_pred_mode);
        if(IS_INTRA4x4(type))for(unsigned j=0;j<16;j++)
            v=r69_mix(v,&sl->intra4x4_pred_mode_cache[scan8[j]],1);
    }else{
        /* Only canonical written-back vectors, not stale inactive caches. */
        unsigned base=h->mb2b_xy[mb];
        for(unsigned l=0;l<2;l++)if(USES_LIST(type,l))for(unsigned j=0;j<16;j++){
            unsigned q=(j/8)*2+(j%4)/2;
            int8_t ref=h->cur_pic.ref_index[l][mb*4+q];
            v=r69_mix(v,&ref,1);
            if(ref>=0)v=r69_mix(v,h->cur_pic.motion_val[l][base+(j/4)*h->b_stride+j%4],4);
        }
    }
    r69_digest[0]=a;r69_digest[1]=b;r69_digest[2]=v;r69_digest_ticks+=svcGetSystemTick()-t;
}
static void r69_clear(const H264Context *h,H264SliceContext *sl){
    /* 8-bit 4:2:0: luma blocks 0..15, U 16..19, V 32..35.
     * Each block has 16 int16 coefficients. Preserve the discontiguous
     * V offset; luma DC scratch uses the first 32-entry plane.
     * Full clear at first MB keeps inactive storage canonical for digests. */
    if(!r149_ref_current&&!r149_target_current&&(r74_flags&1)&&r69_mode>=2&&h->ps.sps&&!h->pixel_shift&&
       h->ps.sps->chroma_format_idc==1&&h->ps.sps->bit_depth_luma==8&&
       (sl->mb_x||sl->mb_y)){
        memset(sl->mb,0,20*16*sizeof(int16_t));
        memset(sl->mb+32*16,0,4*16*sizeof(int16_t));
        memset(sl->mb_luma_dc[0],0,sizeof sl->mb_luma_dc[0]);
    }else{
        r149_coeff_clear(sl);
    }
}
int __real_ff_h264_decode_mb_cabac(const H264Context*,H264SliceContext*);
int __real_ff_h264_decode_mb_cavlc(const H264Context*,H264SliceContext*);
int __wrap_ff_h264_decode_mb_cabac(const H264Context *h,H264SliceContext *sl)
{
    /* The existing stock-arithmetic discard clone is now also qualified
     * for exact no-pixel references. No new CABAC arithmetic or list
     * semantic shortcut. CAVLC unchanged. */
    if(r150_discard_exact&&(r149_ref_current||r149_target_current)&&
       h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE)){
        if(!sl->mb_x&&!sl->mb_y)r149_coeff_clear(sl);
        return r106_discard_mb_cabac(h,sl);
    }
    if(!r65_profile)return __real_ff_h264_decode_mb_cabac(h,sl);
    if(r106_active&&h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE)){
        uint64_t t=0;
        int sample=vp_r108_enable&&!r106_verify&&((r69_mbs&63)==(r109_mode?r109_offset:0));
        if(r106_verify||sample)t=svcGetSystemTick();
        /* Modes 0/1 keep the existing clearing. Modes 2/3 never read or
         * store residual values; first macroblock still canonicalized. */
        if(r106_mode<2||(!sl->mb_x&&!sl->mb_y))r69_clear(h,sl);
        if(r106_verify){r106_clear_ticks+=svcGetSystemTick()-t;t=svcGetSystemTick();}
        int rc=r106_mode==0?__real_ff_h264_decode_mb_cabac(h,sl):
            r106_mode==3?r106_special_mb_cabac(h,sl):
            r110_mode==1?r106_clz_mb_cabac(h,sl):
            r110_mode==2?r106_pred_mb_cabac(h,sl):
            r110_mode==3?r106_bypass_mb_cabac(h,sl):r106_discard_mb_cabac(h,sl);
        if(sample){r108_parse_sample+=svcGetSystemTick()-t;r108_parse_n++;}
        if(r106_verify){
            r106_parse_ticks+=svcGetSystemTick()-t;
            /* Position and arithmetic state at every MB; all context
             * bytes checked once at slice end. No pointer values hashed. */
            uint32_t v[3]={(uint32_t)sl->cabac.low,(uint32_t)sl->cabac.range,
                (uint32_t)(sl->cabac.bytestream-sl->cabac.bytestream_start)};
            r106_cabac_hash=r69_mix(r106_cabac_hash,v,sizeof v);
        }
        return rc;
    }
    if(r69_mode&&!r63_import)r69_clear(h,sl);
    if((r74_flags&2)&&r69_mode>=2)return __real_ff_h264_decode_mb_cabac(h,sl);
    uint64_t t=svcGetSystemTick();
    int rc=__real_ff_h264_decode_mb_cabac(h,sl);
    r65_entropy+=svcGetSystemTick()-t;r65_calls++;return rc;
}
int __wrap_ff_h264_decode_mb_cavlc(const H264Context *h,H264SliceContext *sl)
{
    if(!r65_profile)return __real_ff_h264_decode_mb_cavlc(h,sl);
    if(r69_mode&&!r63_import)r69_clear(h,sl);
    if((r74_flags&2)&&r69_mode>=2)return __real_ff_h264_decode_mb_cavlc(h,sl);
    uint64_t t=svcGetSystemTick();
    int rc=__real_ff_h264_decode_mb_cavlc(h,sl);
    r65_entropy+=svcGetSystemTick()-t;r65_calls++;return rc;
}
/* Confirmed 8-byte x 4-row MVD raster tile layout. Fuse the two
 * full-frame copies and chroma separation, without touching raw DPB. */
static void r65_planar(AVFrame *f,const uint8_t *s)
{
    for(unsigned y=0;y<1088;y+=4){
        uint8_t *d=f->data[0]+y*f->linesize[0];
        for(unsigned x=0;x<1920;x+=8,s+=32){
            memcpy(d+x,s,8);memcpy(d+x+f->linesize[0],s+8,8);
            memcpy(d+x+2*f->linesize[0],s+16,8);
            memcpy(d+x+3*f->linesize[0],s+24,8);
        }
    }
    for(unsigned y=0;y<544;y+=4){
        for(unsigned x=0;x<960;x+=4,s+=32){
            for(unsigned r=0;r<4;r++){
                uint32_t a,b,u,v;
                memcpy(&a,s+8*r,4);memcpy(&b,s+8*r+4,4);
                u=(a&255)|((a>>8)&0xff00)|((b&255)<<16)|((b&0xff0000)<<8);
                v=((a>>8)&255)|((a>>16)&0xff00)|((b&0xff00)<<8)|(b&0xff000000);
                memcpy(f->data[1]+(y+r)*f->linesize[1]+x,&u,4);
                memcpy(f->data[2]+(y+r)*f->linesize[2]+x,&v,4);
            }
        }
    }
}
/* Experimental spatial-direct-only reference metadata import. Hardware
 * stores a selected list (L0 if available, else L1), not both lists.
 * Canonical partition inference is not unique. Never use for temporal
 * direct, fields, multiple slices, long-term-reference substitution,
 * or production playback without broader validation. */
static uint32_t r66_be(const uint8_t *p)
{
    return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];
}
static int r66_sign(unsigned v,unsigned bits)
{
    return (int)(v^(1u<<(bits-1)))-(1<<(bits-1));
}
static int r66_meta(const H264Context *h,H264Picture *p,const uint8_t *packed)
{
    static const unsigned order[16]={0,1,4,5,2,3,6,7,8,9,12,13,10,11,14,15};
    for(unsigned y=0;y<68;y++)for(unsigned x=0;x<120;x++){
        unsigned mb=y*h->mb_stride+x,b=h->mb2b_xy[mb];
        uint32_t a[16],key[16];int8_t refs[4];
        const uint8_t *src=packed+(y*120+x)*64;
        for(unsigned j=0;j<16;j++)a[j]=r66_be(src+4*j);
        if((a[0]&31)>1)return 0;
        int inter=(a[0]&31)==1;
        for(unsigned q=0;q<4;q++){
            refs[q]=inter?(a[6+q]&31):-1;
            if(inter&&(refs[q]>15||(a[2+q]&31)>15))return 0;
            p->ref_index[0][mb*4+q]=refs[q];
            p->ref_index[1][mb*4+q]=-1;
        }
        for(unsigned j=0;j<16;j++){
            unsigned q=order[j],part=(q/8)*2+(q%4)/2;
            unsigned i=b+(q/4)*h->b_stride+q%4;
            int vx=inter?r66_sign(a[j]>>18,14):0;
            int vy=inter?r66_sign((a[j]>>5)&8191,13):0;
            p->motion_val[0][i][0]=vx;p->motion_val[0][i][1]=vy;
            p->motion_val[1][i][0]=p->motion_val[1][i][1]=0;
            /* Equality of chosen vector, DPB token and selected index.
             * Use a 64-bit-like split comparison via compact key; the
             * full signed vector is also compared below. */
            key[q]=(a[2+part]&31)<<5|(a[6+part]&31);
        }
        if(!inter){p->mb_type[mb]=MB_TYPE_INTRA16x16;continue;}
        int uniform=1,hor=1,vert=1;
        for(unsigned q=0;q<16;q++){
            unsigned i=b+(q/4)*h->b_stride+q%4;
            unsigned base[3]={0,q>=8?8:0,q%4>=2?2:0};
            int *ok[3]={&uniform,&hor,&vert};
            for(unsigned k=0;k<3;k++){
                unsigned t=base[k],j=b+(t/4)*h->b_stride+t%4;
                if(key[q]!=key[t]||p->motion_val[0][i][0]!=p->motion_val[0][j][0]||
                    p->motion_val[0][i][1]!=p->motion_val[0][j][1])*ok[k]=0;
            }
        }
        p->mb_type[mb]=(uniform?MB_TYPE_16x16:hor?MB_TYPE_16x8:vert?MB_TYPE_8x16:MB_TYPE_8x8)|MB_TYPE_L0;
    }
    return 1;
}
/* Bounded QA-only cache, keyed by coded AU identity and frame backing.
 * Copies are owned by this experiment, never aliases to recycled MVD DPB.
 * Keep at most 36 records for the frozen fixture. */
int r67_variant;
unsigned r67_full,r67_blocks,r67_copies,r67_hits;
uint64_t r67_copy_ticks,r67_expand_ticks;
typedef struct {
    uint8_t *packed;
    const uint8_t *backing;
    int64_t pts;
    unsigned full, borrowed, projected, exact;
    uint8_t seen[(8160+7)/8];
} r67_entry;
static r67_entry r67_cache[180];
/* CPU-owned flags, only set for immutable committed exact dispositions.
 * The planner never reads the CPU's FFmpeg arrays. */
unsigned r149_ref_direct,r149_target_direct;
extern int r149_ref_matches(unsigned id,int col,int is_b);
/* QA-only projection of inactive colocated-reference motion fields.
 * The guarded CPU branch permits only progressive spatial direct; FFmpeg
 * h264_direct.c tests !IS_INTRA and ref_index before dereferencing MV lists.
 * Keep mb_type, both ref_index arrays and ALL active list0 vectors exact.
 * Verification deliberately poisons inactive values to detect stale reads. */
int r118_meta_sparse;
uint64_t r118_meta_inactive_bytes;
static r67_entry *r67_active;
static H264Picture *r67_col;
extern int r114_defer;
extern void r114_first_direct(unsigned serial,unsigned mb);
static int r114_pending_slot=-1;
static int r114_direct_seen;
/* Explicit experimental modes only: 1 exact per-direct differential,
 * 2 compact-only. The per-epoch 180-slot projection pool belongs solely
 * to the entropy worker and uses the existing rolling AU/backing identity.
 * No alias into reusable raw metadata and no per-block allocation. */
int r133_mode;
int r148_native;
extern int r133_probe;
extern uint32_t r133_au_hash;
static uint8_t *r133_pool,*r133_view;
static uint8_t *r143_other;
int r143_probe;
unsigned r143_count,r143_bad;
r143_row r143_rows[R143_PAIRS];
void r143_reset_measurements(void){
    r143_count=r143_bad=0;
    memset(r143_rows,0,sizeof r143_rows);
}
/* Identical loop and stores, one bounded real immutable metadata snapshot.
   Separate functions ensure no branch in the measured per-MB path. */
static __attribute__((noinline)) int r143_stock_frame(const uint8_t *packed,uint8_t *out,uint64_t *avoided){
    uint64_t n=0;
    for(unsigned i=0;i<8160;i++){
        if(!r133_project_mb(packed+i*64,&out[i]))return 0;
        n+=11u+((out[i]&R133_SHAPE_MASK)!=R133_INTRA?64u:0u);
    }
    *avoided=n;return 1;
}
static __attribute__((noinline)) int r143_trial_frame(const uint8_t *packed,uint8_t *out,uint64_t *avoided){
    uint64_t n=0;
    for(unsigned i=0;i<8160;i++){
        if(!r139_project_mb(packed+i*64,&out[i]))return 0;
        n+=11u+((out[i]&R133_SHAPE_MASK)!=R133_INTRA?64u:0u);
    }
    *avoided=n;return 1;
}
static uint32_t r143_digest(const uint8_t *p){
    uint32_t h=2166136261u;
    for(unsigned i=0;i<8160;i++)h=(h^p[i])*16777619u;
    return h;
}
static int r143_sample(unsigned frame,unsigned slot,const uint8_t *packed,uint8_t *view,uint64_t *avoided){
    /* All 68 rows must be published before either helper runs. Common CPU
       owner still owns slot; caller releases once after both reads finish. */
    uint64_t t=svcGetSystemTick();
    if(!r143_other||!r113_wait_tail(slot))return 0;
    r143_row *r=&r143_rows[r143_count];
    *r=(r143_row){.frame=frame,.slot=slot,.reverse=r143_count&1u,.tail_ticks=svcGetSystemTick()-t};
    memset(r143_other,0,8160);
    if(r->reverse){
        t=svcGetSystemTick();
        r->trial_ok=r143_trial_frame(packed,r143_other,&r->trial_avoided);
        r->trial_ticks=svcGetSystemTick()-t;
        t=svcGetSystemTick();
        r->stock_ok=r143_stock_frame(packed,view,&r->stock_avoided);
        r->stock_ticks=svcGetSystemTick()-t;
    }else{
        t=svcGetSystemTick();
        r->stock_ok=r143_stock_frame(packed,view,&r->stock_avoided);
        r->stock_ticks=svcGetSystemTick()-t;
        t=svcGetSystemTick();
        r->trial_ok=r143_trial_frame(packed,r143_other,&r->trial_avoided);
        r->trial_ticks=svcGetSystemTick()-t;
    }
    if(r->stock_ok&&r->trial_ok){
        for(unsigned i=0;i<8160;i++)r->mismatch+=view[i]!=r143_other[i];
        r->stock_digest=r143_digest(view);
        r->trial_digest=r143_digest(r143_other);
    }else r->mismatch=8160;
    if(!r->stock_ok||!r->trial_ok||r->mismatch||r->stock_avoided!=r->trial_avoided)r143_bad++;
    r143_count++;
    /* Candidate never published. A rejected candidate marks diagnostic red;
       a rejected canonical decode retains existing fail-closed behavior. */
    *avoided=r->stock_avoided;
    return r->stock_ok;
}
unsigned r133_frames,r133_direct,r133_bad,r152_exact_views,r152_exact_blocks;
uint64_t r152_exact_ticks;
uint64_t r133_ticks,r133_avoided;
int r133_begin(void){
    if(!r133_mode)return 1;
    if(r133_pool||r133_mode<1||r133_mode>2||r73_mode!=2||r114_defer)return 0;
    r133_pool=malloc(sizeof r67_cache/sizeof r67_cache[0]*8160u);
    if(r133_pool&&r143_probe){
        r143_other=malloc(8160u);
        if(!r143_other){free(r133_pool);r133_pool=NULL;}
    }
    return r133_pool!=NULL;
}
void r67_reset(void){
    for(unsigned i=0;i<180;i++){if(!r67_cache[i].borrowed)free(r67_cache[i].packed);memset(&r67_cache[i],0,sizeof(r67_cache[i]));}
    r67_active=NULL;r67_col=NULL;
    free(r133_pool);r133_pool=r133_view=NULL;
    free(r143_other);r143_other=NULL;
    r133_frames=r133_direct=r133_bad=r152_exact_views=r152_exact_blocks=0;r133_ticks=r133_avoided=r152_exact_ticks=0;
    r67_full=r67_blocks=r67_copies=r67_hits=0;r67_copy_ticks=r67_expand_ticks=0;
    r118_meta_inactive_bytes=0;
}
static uint32_t r67_word(const uint8_t *p){
    uint32_t v;memcpy(&v,p,4);return __builtin_bswap32(v);
}
static uint32_t r67_mv(uint32_t v){
    return (uint16_t)r66_sign(v>>18,14)|((uint32_t)(uint16_t)r66_sign((v>>5)&8191,13)<<16);
}
static int r67_block(const H264Context *h,H264Picture *p,const uint8_t *src,unsigned x,unsigned y){
    static const unsigned order[16]={0,1,4,5,2,3,6,7,8,9,12,13,10,11,14,15};
    unsigned mb=y*h->mb_stride+x,b=h->mb2b_xy[mb];
    uint32_t a[16],key[4],row[16];
    a[0]=r67_word(src);
    unsigned mode=a[0]&31;
    if(mode>1)return 0;
    memset(p->ref_index[1]+4*mb,255,4);
    const int sparse=r118_meta_sparse&&r73_mode==2&&r67_variant==3;
    if(!mode){
        memset(p->ref_index[0]+4*mb,255,4);
        if(!sparse||r106_verify)for(unsigned r=0;r<4;r++){
            memset(p->motion_val[0]+b+r*h->b_stride,sparse?0x5a:0,16);
            memset(p->motion_val[1]+b+r*h->b_stride,sparse?0xa5:0,16);
        }
        if(sparse)r118_meta_inactive_bytes+=128;
        p->mb_type[mb]=MB_TYPE_INTRA16x16;return 1;
    }
    for(unsigned j=1;j<16;j++)a[j]=r67_word(src+4*j);
    for(unsigned q=0;q<4;q++){
        unsigned ref=a[6+q]&31,slot=a[2+q]&31;
        if(ref>15||slot>15)return 0;
        p->ref_index[0][mb*4+q]=ref;
        key[q]=slot<<5|ref;
    }
    unsigned uniform=1;
    for(unsigned j=1;j<16;j++)uniform&=(a[j]>>5)==(a[0]>>5);
    uniform&=key[0]==key[1]&&key[0]==key[2]&&key[0]==key[3];
    unsigned shape=MB_TYPE_16x16;
    if(uniform){
        uint32_t v=r67_mv(a[0]),r[4]={v,v,v,v};
        for(unsigned k=0;k<4;k++)memcpy(p->motion_val[0]+b+k*h->b_stride,r,16);
    }else{
        unsigned hor=1,vert=1;
        for(unsigned j=0;j<16;j++)row[order[j]]=a[j]>>5;
        for(unsigned q=0;q<16;q++){
            unsigned part=(q/8)*2+(q%4)/2,t=q>=8?8:0,u=q%4>=2?2:0;
            hor&=row[q]==row[t]&&key[part]==key[t/8*2+(t%4)/2];
            vert&=row[q]==row[u]&&key[part]==key[u/8*2+(u%4)/2];
        }
        shape=hor?MB_TYPE_16x8:vert?MB_TYPE_8x16:MB_TYPE_8x8;
        for(unsigned j=0;j<16;j++)row[order[j]]=r67_mv(a[j]);
        for(unsigned r=0;r<4;r++)memcpy(p->motion_val[0]+b+r*h->b_stride,row+4*r,16);
    }
    if(!sparse||r106_verify)for(unsigned r=0;r<4;r++)memset(p->motion_val[1]+b+r*h->b_stride,sparse?0xa5:0,16);
    if(sparse)r118_meta_inactive_bytes+=64;
    p->mb_type[mb]=shape|MB_TYPE_L0;
    return 1;
}
static int r67_expand(const H264Context *h,H264Picture *p,const uint8_t *src,int fast,int slot){
    uint64_t t=svcGetSystemTick();
    int ok=1;
    if(!fast)ok=r66_meta(h,p,src);
    else for(unsigned y=0;y<68&&ok;y++){
        if(y==17&&slot>=0&&!r113_wait_tail(slot)){ok=0;break;}
        for(unsigned x=0;x<120;x++)
            if(!r67_block(h,p,src+(y*120+x)*64,x,y)){ok=0;break;}
    }
    r67_expand_ticks+=svcGetSystemTick()-t;
    r67_full++;r67_blocks+=8160;return ok;
}
static int r67_save(H264Picture *p,const uint8_t *src){
    int id=r93_slot_for_pts(p->f->pts);
    if(id<0||!p->f->buf[0])return 0;
    r67_entry *e=&r67_cache[id];
    if(e->backing){
        if(e->pts==p->f->pts||!e->borrowed)return 0;
        memset(e,0,sizeof *e);
    }
    uint64_t t=svcGetSystemTick();
    if(r73_mode==1||r73_mode==2||(r73_mode==3&&!r73_needed_id(id))){e->packed=NULL;e->borrowed=1;}
    else if(r69_mode>=2){e->packed=(uint8_t*)src;e->borrowed=1;}
    else{e->packed=malloc(8160u*64);if(!e->packed)return 0;memcpy(e->packed,src,8160u*64);}
    e->pts=p->f->pts;e->backing=p->f->buf[0]->data;
    r67_copy_ticks+=svcGetSystemTick()-t;r67_copies+=!e->borrowed;
    return 1;
}
static int r133_prepare(const H264Context *h,H264SliceContext *sl,H264Picture *p,r67_entry *e,unsigned slot){
    unsigned bad=0;
    if(!r133_pool||slot>=sizeof r67_cache/sizeof r67_cache[0])bad|=1u;
    if(r69_mode!=3||r73_mode!=2||r75_mode!=2||r78_mode!=2||r67_variant!=3)bad|=2u;
    if(!h->droppable||FIELD_OR_MBAFF_PICTURE(h)||h->avctx->active_thread_type)bad|=4u;
    if(h->x264_build<=33U||h->pixel_shift||!h->ps.sps)bad|=8u;
    if(h->ps.sps&&(h->ps.sps->chroma_format_idc!=1||h->ps.sps->bit_depth_luma!=8||
       !h->ps.sps->direct_8x8_inference_flag))bad|=16u;
    if(p->mbaff||p->field_picture)bad|=32u;
    _Static_assert(PICT_FRAME==3&&DELAYED_PIC_REF==4,"pinned H264 reference mask ABI");
    if(!r133_ref_is_frame((unsigned)sl->ref_list[1][0].reference))bad|=64u;
    if(r114_defer)bad|=128u;
    if(bad){
        av_log(h->avctx,AV_LOG_ERROR,
            "r133 guard mask=%u slot=%u pool=%d mode=%d/%d/%d/%d/%d droppable=%d field=%d thread=%d build=%u pixel_shift=%d sps=%d chroma=%d depth=%d direct8=%d col_mbaff=%d col_field=%d ref_flags=%d defer=%d\n",
            bad,slot,!!r133_pool,r69_mode,r73_mode,r75_mode,r78_mode,r67_variant,h->droppable,
            !!FIELD_OR_MBAFF_PICTURE(h),h->avctx->active_thread_type,h->x264_build,h->pixel_shift,!!h->ps.sps,
            h->ps.sps?h->ps.sps->chroma_format_idc:0,h->ps.sps?h->ps.sps->bit_depth_luma:0,
            h->ps.sps?h->ps.sps->direct_8x8_inference_flag:0,p->mbaff,p->field_picture,sl->ref_list[1][0].reference,r114_defer);
        return 0;
    }
    uint8_t *view=r133_pool+slot*8160u;
    /* CPU has already completed and retained exact stock entropy state
     * for this immutable owner. Existing r67_prepare verified backing
     * and slot/POS identity; this path never waits for or reads MVD raw. */
    if(r152_reuse_exact==R153_CAPTURE_FULL_QA&&e->exact){
        if(!e->full||r133_mode!=2||!r149_enabled||e->packed||!p->f||!p->f->buf[0]||
           e->backing!=p->f->buf[0]->data||e->pts!=p->f->pts)return 0;
        if(!e->projected){
            uint64_t t=svcGetSystemTick();
            for(unsigned y=0;y<68;y++)for(unsigned x=0;x<120;x++){
                if(!r152_picture_project(h,p,x,y,&view[y*120+x])){
                    av_log(h->avctx,AV_LOG_ERROR,"r152 owned exact projection refused slot=%u mb=%u/%u\n",slot,x,y);
                    return 0;
                }
            }
            e->projected=1;
            uint64_t dt=svcGetSystemTick()-t;
            r152_exact_ticks+=dt;r152_exact_views++;r152_exact_blocks+=8160;
            r133_frames++;r133_ticks+=dt;r67_blocks+=8160;r67_expand_ticks+=dt;
        }else r67_hits++;
        r67_active=e;r67_col=p;r133_view=view;return 1;
    }
    if(!e->projected){
        const uint8_t *packed=r73_wait_meta(slot);
        if(!packed){av_log(h->avctx,AV_LOG_ERROR,"r133 raw wait refused slot=%u\n",slot);return 0;}
        uint64_t t=svcGetSystemTick(),avoided=0;
        if(r143_probe&&r143_count<R143_PAIRS&&r133_frames>=12&&
            (r133_frames-12)%24==0){
            if(!r143_sample(r133_frames,slot,packed,view,&avoided)){
                av_log(h->avctx,AV_LOG_ERROR,"r143 sample canonical projection refused slot=%u\n",slot);return 0;
            }
        }else if(r144_arm==2||r148_native){
            /* Opt-in matched candidate: same early-prefix/tail ownership and
               canonical output view, no diagnostic duplicate or new release. */
            for(unsigned y=0;y<68;y++){
                if(y==17&&!r113_wait_tail(slot)){av_log(h->avctx,AV_LOG_ERROR,"r144 tail wait refused slot=%u\n",slot);return 0;}
                for(unsigned x=0;x<120;x++){
                    unsigned i=y*120+x;
                    if(!r139_project_mb(packed+i*64,&view[i])){
                        av_log(h->avctx,AV_LOG_ERROR,"r144 projection refused slot=%u mb=%u\n",slot,i);return 0;
                    }
                    avoided+=11u+((view[i]&R133_SHAPE_MASK)!=R133_INTRA?64u:0u);
                }
            }
        }else for(unsigned y=0;y<68;y++){
            if(y==17&&!r113_wait_tail(slot)){av_log(h->avctx,AV_LOG_ERROR,"r133 tail wait refused slot=%u\n",slot);return 0;}
            for(unsigned x=0;x<120;x++){
                unsigned i=y*120+x;
                if(!r133_project_mb(packed+i*64,&view[i])){
                    av_log(h->avctx,AV_LOG_ERROR,"r133 projection refused slot=%u mb=%u\n",slot,i);return 0;
                }
                avoided+=11u+((view[i]&R133_SHAPE_MASK)!=R133_INTRA?64u:0u);
            }
        }
        uint64_t dt=svcGetSystemTick()-t;
        if(r144_arm)r144_projection_note(p->f->pts,p->poc,(unsigned)p->frame_num,slot,r143_digest(view),(unsigned)avoided,dt);
        r133_ticks+=dt;r133_frames++;
        if(r133_mode==1){
            if(!r67_expand(h,p,packed,1,slot))return 0;
            e->full=1;
        }else{
            r133_avoided+=avoided;r67_blocks+=8160;r67_expand_ticks+=dt;
        }
        e->projected=1;
        r73_release_meta(slot);e->packed=NULL;
    }else{
        if(r133_mode==1&&!e->full)return 0;
        r67_hits++;
    }
    r67_active=e;r67_col=p;r133_view=view;
    return 1;
}
static int r149_cpu_header_ok(const H264Context *h,const H264SliceContext *sl){
    return r149_enabled&&r133_mode==2&&r148_native&&r69_mode==3&&r73_mode==2&&
        r75_mode==2&&r78_mode==2&&r67_variant==3&&!r114_defer&&
        h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE)&&
        (r149_ref_current?r158_exact_header_supported(h,sl):r149_header_supported(h,sl));
}
static int r149_exact_col(const H264SliceContext *sl){
    if(!r149_col_header_supported(sl))return -1;
    const H264Picture *p=sl->ref_list[1][0].parent;
    if(!p->f->buf[0]||!p->mb_type||!p->motion_val[0]||!p->motion_val[1]||
       !p->ref_index[0]||!p->ref_index[1])return -1;
    int slot=r93_slot_for_pts(p->f->pts);
    if(slot<0)return -1;
    const r67_entry *e=&r67_cache[slot];
    return e->exact&&e->full&&e->pts==p->f->pts&&e->backing==p->f->buf[0]->data?slot:-1;
}
static int r67_prepare(const H264Context *h,H264SliceContext *sl){
    r67_active=NULL;r67_col=NULL;r133_view=NULL;r114_pending_slot=-1;r114_direct_seen=0;
    if(r149_target_current){
        int col=r149_exact_col(sl);
        if(!r149_cpu_header_ok(h,sl)||!h->droppable||sl->slice_type_nos!=AV_PICTURE_TYPE_B||
           col<0||!h->cur_pic_ptr||!h->cur_pic_ptr->f||
           !r73_dependency(r93_slot_for_pts(h->cur_pic_ptr->f->pts),col)){
            av_log(h->avctx,AV_LOG_ERROR,"r149 exact target owner refused col=%d\n",col);return 0;
        }
        /* The original FFmpeg direct implementation consumes the actual
         * complete metadata from entropy, not a synthetic raw L0. */
        return 1;
    }
    if(sl->slice_type_nos!=AV_PICTURE_TYPE_B||!sl->direct_spatial_mv_pred||!sl->ref_count[1]){
        if(r133_mode)av_log(h->avctx,AV_LOG_ERROR,"r133 base rejected slice=%d spatial=%d refs1=%d\n",sl->slice_type_nos,sl->direct_spatial_mv_pred,sl->ref_count[1]);
        return 0;
    }
    H264Picture *p=(H264Picture*)sl->ref_list[1][0].parent;
    if(!p||p->long_ref||!p->f||!p->f->buf[0]||!p->mb_type||!p->motion_val[0]||!p->motion_val[1]||
       !p->ref_index[0]||!p->ref_index[1]){
        if(r133_mode)av_log(h->avctx,AV_LOG_ERROR,"r133 base rejected col backing/long reference\n");
        return 0;
    }
    int slot=r93_slot_for_pts(p->f->pts);
    if(slot<0){if(r133_mode)av_log(h->avctx,AV_LOG_ERROR,"r133 base rejected slot\n");return 0;}
    r67_entry *e=&r67_cache[slot];
    if(e->pts!=p->f->pts||e->backing!=p->f->buf[0]->data){
        if(r133_mode)av_log(h->avctx,AV_LOG_ERROR,"r133 base rejected identity slot=%d\n",slot);
        return 0;
    }
    if(r73_mode){
        if(!h->cur_pic_ptr||!h->cur_pic_ptr->f||!r73_dependency(r93_slot_for_pts(h->cur_pic_ptr->f->pts),slot)){
            if(r133_mode)av_log(h->avctx,AV_LOG_ERROR,"r133 base rejected dependency slot=%d\n",slot);
            return 0;
        }
        if(r73_mode==1)return 1;
        if(r133_mode&&h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE))
            return r133_prepare(h,sl,p,e,(unsigned)slot);
        if(e->projected&&!e->full)return 0;
        if(e->full){r67_hits++;return 1;}
        if(r73_mode==2&&r114_defer&&r67_variant==3&&
            h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE)&&h->droppable){
            r114_pending_slot=slot;r67_col=p;return 1;
        }
        if(r73_mode==2)e->packed=(uint8_t*)r73_wait_meta(slot);
    }
    if(!e->packed)return 0;
    if(r67_variant==4){r67_active=e;r67_col=p;return 1;}
    if(e->full){r67_hits++;return 1;}
    if(!r67_expand(h,p,e->packed,r67_variant==3,r73_mode==2?slot:-1))return 0;
    e->full=1;
    if(r73_mode==2){r73_release_meta(slot);e->packed=NULL;}
    if(r73_mode==3){if(!e->borrowed)free(e->packed);e->packed=NULL;e->borrowed=1;}
    return 1;
}
void __real_ff_h264_pred_direct_motion(const H264Context*,H264SliceContext*,int*);
typedef struct {
    int16_t mv[2][5*8][2];
    int8_t ref[2][5*8];
    uint16_t sub[4];
} r133_verify_cache;
_Static_assert(sizeof(((r133_verify_cache*)0)->mv)==sizeof(((H264SliceContext*)0)->mv_cache),"r133 MV ABI");
_Static_assert(sizeof(((r133_verify_cache*)0)->ref)==sizeof(((H264SliceContext*)0)->ref_cache),"r133 ref ABI");
_Static_assert(sizeof(((r133_verify_cache*)0)->sub)==sizeof(((H264SliceContext*)0)->sub_mb_type),"r133 sub ABI");
static void r133_get_cache(r133_verify_cache *c,const H264SliceContext *sl){
    memcpy(c->mv,sl->mv_cache,sizeof c->mv);
    memcpy(c->ref,sl->ref_cache,sizeof c->ref);
    memcpy(c->sub,sl->sub_mb_type,sizeof c->sub);
}
static void r133_put_cache(H264SliceContext *sl,const r133_verify_cache *c){
    memcpy(sl->mv_cache,c->mv,sizeof c->mv);
    memcpy(sl->ref_cache,c->ref,sizeof c->ref);
    memcpy(sl->sub_mb_type,c->sub,sizeof c->sub);
}
static int r133_direct_call(const H264Context *h,H264SliceContext *sl,int *type){
    if(!r133_view||!r67_active||!r67_active->projected||!r67_col||
       !sl->direct_spatial_mv_pred||sl->ref_list[1][0].parent!=r67_col||
       IS_INTERLACED(*type)||sl->mb_x<0||sl->mb_x>=120||sl->mb_y<0||sl->mb_y>=68)
        return 0;
    uint8_t col=r133_view[sl->mb_y*120+sl->mb_x];
    if((col&R133_SHAPE_MASK)>R133_8x8)return 0;
    r133_direct++;
    if(r133_mode==1){
        if(!r67_active->full)return 0;
        r133_verify_cache a,b,c;int original=*type,expected;
        r133_get_cache(&a,sl);
        r133_spatial(sl,type,col);expected=*type;r133_get_cache(&b,sl);
        r133_put_cache(sl,&a);*type=original;
        __real_ff_h264_pred_direct_motion(h,sl,type);r133_get_cache(&c,sl);
        if(expected!=*type||memcmp(b.mv,c.mv,sizeof b.mv)||
           memcmp(b.ref,c.ref,sizeof b.ref)||memcmp(b.sub,c.sub,sizeof b.sub))return 0;
    }else r133_spatial(sl,type,col);
    return 1;
}
void __wrap_ff_h264_pred_direct_motion(const H264Context *h,H264SliceContext *sl,int *type){
    if((r149_ref_current||r149_target_current)&&
       h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE)){
        if(r149_ref_current)r149_ref_direct++;else r149_target_direct++;
        __real_ff_h264_pred_direct_motion(h,sl,type);return;
    }
    if(r66_bypass&&!r63_import&&r73_mode==2&&r67_variant==3&&
        h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE)&&h->droppable){
        if(!r114_direct_seen){
            r114_direct_seen=1;
            if(h->cur_pic_ptr&&h->cur_pic_ptr->f)
                r114_first_direct((unsigned)h->cur_pic_ptr->f->pts+1,sl->mb_y*120+sl->mb_x);
        }
        if(r114_pending_slot>=0){
            unsigned slot=r114_pending_slot;r67_entry *e=&r67_cache[slot];
            r114_pending_slot=-1;
            if(r67_col!=sl->ref_list[1][0].parent||!r67_col||e->pts!=r67_col->f->pts||
               e->backing!=r67_col->f->buf[0]->data){
                r63_import_error=1;return;
            }
            e->packed=(uint8_t*)r73_wait_meta(slot);
            if(!e->packed||!r67_expand(h,r67_col,e->packed,1,slot)){
                r63_import_error=1;return;
            }
            e->full=1;r73_release_meta(slot);e->packed=NULL;
        }
    }
    if(r133_mode&&r66_bypass&&!r63_import&&r73_mode==2&&r67_variant==3&&
       h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE)&&h->droppable){
        if(!r133_direct_call(h,sl,type)){r133_bad++;r63_import_error=1;}
        return;
    }
    if(r66_bypass&&r67_variant==4&&!r63_import){
        if(!r67_active||r67_col!=sl->ref_list[1][0].parent||sl->mb_x<0||sl->mb_x>=120||sl->mb_y<0||sl->mb_y>=68){
            r63_import_error=1;return;
        }
        unsigned i=sl->mb_y*120+sl->mb_x;
        uint8_t mask=1u<<(i&7);
        if(!(r67_active->seen[i/8]&mask)){
            uint64_t t=svcGetSystemTick();
            if(!r67_block(h,r67_col,r67_active->packed+i*64,sl->mb_x,sl->mb_y)){r63_import_error=1;return;}
            r67_active->seen[i/8]|=mask;r67_blocks++;
            r67_expand_ticks+=svcGetSystemTick()-t;
        }else r67_hits++;
    }
    __real_ff_h264_pred_direct_motion(h,sl,type);
}
AVCodecContext *r90_plan_ctx;
AVCodecContext *r95_cpu_ctx;
AVCodecContext *r94_header_ctx;
extern void app_log(const char *fmt,...);
#include "libavutil/adler32.h"
typedef struct {
    uint32_t hash;
    int frame_num,prev_frame,poc_lsb,prev_poc_lsb,short_count;
    int64_t ref[5];
} r95_snapshot;
typedef struct {
    uint32_t packet;
    unsigned bytes;
    int64_t serial;
    r95_snapshot pre,post;
    unsigned pre_ready,post_ready;
} r95_entry;
static r95_entry r95_plan_entries[180];
static unsigned r95_slot[2],r95_packet_ok,r95_pre_ok,r95_post_ok,r95_pre_bad,r95_post_bad,r95_queue_bad[2];
static int r95_context(AVCodecContext *av){
    if(av==__atomic_load_n(&r90_plan_ctx,__ATOMIC_ACQUIRE))return 0;
    if(av==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE))return 1;
    return -1;
}
static uint32_t r95_mix(uint32_t h,uint32_t v){return (h^v)*16777619u;}
static r95_snapshot r95_snapshot_state(const H264Context *h,int post){
    r95_snapshot a={0};
    a.frame_num=h->poc.frame_num;a.prev_frame=h->poc.prev_frame_num;
    a.poc_lsb=h->poc.poc_lsb;a.prev_poc_lsb=h->poc.prev_poc_lsb;
    a.short_count=h->short_ref_count;
    uint32_t k=2166136261u;
    k=r95_mix(k,a.frame_num);k=r95_mix(k,a.prev_frame);
    k=r95_mix(k,a.poc_lsb);k=r95_mix(k,a.prev_poc_lsb);
    k=r95_mix(k,h->poc.poc_msb);k=r95_mix(k,h->poc.prev_poc_msb);
    k=r95_mix(k,h->poc.frame_num_offset);k=r95_mix(k,h->poc.prev_frame_num_offset);
    k=r95_mix(k,h->short_ref_count);k=r95_mix(k,h->long_ref_count);
    for(unsigned j=0;j<5;j++)a.ref[j]=-1;
    for(int j=0;j<h->short_ref_count&&j<32;j++){
        const H264Picture *p=h->short_ref[j];
        int64_t pts=p&&p->f?p->f->pts:AV_NOPTS_VALUE;
        if(j<5)a.ref[j]=pts;
        k=r95_mix(k,(uint32_t)pts);k=r95_mix(k,(uint64_t)pts>>32);
        if(p){k=r95_mix(k,p->poc);k=r95_mix(k,p->frame_num);}
    }
    if(post&&h->current_slice&&h->cur_pic_ptr){
        const H264SliceContext *sl=h->slice_ctx;
        k=r95_mix(k,h->cur_pic_ptr->poc);
        k=r95_mix(k,sl->slice_type_nos);k=r95_mix(k,sl->pps_id);
        k=r95_mix(k,sl->direct_spatial_mv_pred);
        for(unsigned l=0;l<2;l++){
            k=r95_mix(k,sl->ref_count[l]);
            for(int j=0;j<sl->ref_count[l]&&j<48;j++){
                const H264Picture *p=sl->ref_list[l][j].parent;
                int64_t pts=p&&p->f?p->f->pts:AV_NOPTS_VALUE;
                k=r95_mix(k,(uint32_t)pts);k=r95_mix(k,(uint64_t)pts>>32);
                if(p)k=r95_mix(k,p->poc);
            }
        }
    }
    a.hash=k;return a;
}
static void r95_dump_snapshot(const char *name,const r95_snapshot *a){
    app_log("r95 %s hash=%08lx frame=%d prev=%d poc_lsb=%d prev_poc=%d refs=%d ids=%lld,%lld,%lld,%lld,%lld",
        name,(unsigned long)a->hash,a->frame_num,a->prev_frame,a->poc_lsb,a->prev_poc_lsb,a->short_count,
        (long long)a->ref[0],(long long)a->ref[1],(long long)a->ref[2],(long long)a->ref[3],(long long)a->ref[4]);
}
void r95_diag_reset(void){
    memset(r95_plan_entries,0,sizeof r95_plan_entries);
    r95_slot[0]=r95_slot[1]=0;
    r95_packet_ok=r95_pre_ok=r95_post_ok=r95_pre_bad=r95_post_bad=r95_queue_bad[0]=r95_queue_bad[1]=0;
}
int r95_packet(AVCodecContext *av,unsigned id,const AVPacket *p){
    int ctx=r95_context(av);
    if(ctx<0||id>=180||p->size<=0)return 0;
    r95_slot[ctx]=id;
    uint32_t hash=av_adler32_update(1,p->data,p->size);
    r95_entry *e=&r95_plan_entries[id];
    if(!ctx){
        memset(e,0,sizeof *e);e->packet=hash;e->bytes=p->size;e->serial=p->pts;
    }else{
        if(e->packet!=hash||e->bytes!=(unsigned)p->size||e->serial!=p->pts){
            app_log("r95 packet mismatch slot=%u serial=%lld planner=%08lx cpu=%08lx",id,(long long)p->pts,(unsigned long)e->packet,(unsigned long)hash);
            return 0;
        }
        r95_packet_ok++;
        if(r133_probe||r144_arm)r133_au_hash=hash;
    }
    return 1;
}
void r95_before_slice(H264Context *h){
    int ctx=r95_context(h->avctx);if(ctx<0)return;
    r95_entry *e=&r95_plan_entries[r95_slot[ctx]];
    r95_snapshot a=r95_snapshot_state(h,0);
    if(!ctx){e->pre=a;e->pre_ready=1;}
    else if(e->pre_ready&&e->pre.hash==a.hash)r95_pre_ok++;
    else if(++r95_pre_bad<=3){
        app_log("r95 pre-slice divergence serial=%lld",(long long)e->serial);
        r95_dump_snapshot("planner pre",&e->pre);r95_dump_snapshot("CPU pre",&a);
    }
}
void r95_ff_error(AVCodecContext *av,const char *stage,int rc){
    int ctx=r95_context(av);if(ctx<0)return;
    r95_entry *e=&r95_plan_entries[r95_slot[ctx]];
    app_log("r95 FFmpeg stage=%s ctx=%s serial=%lld rc=%d",stage,ctx?"CPU":"planner",(long long)e->serial,rc);
}
void r95_after_slice(H264Context *h,int rc){
    int ctx=r95_context(h->avctx);if(ctx<0)return;
    r95_entry *e=&r95_plan_entries[r95_slot[ctx]];
    r95_snapshot a=r95_snapshot_state(h,rc>=0);
    if(rc<0){
        r95_queue_bad[ctx]++;
        r95_ff_error(h->avctx,"queue_slice",rc);
        if(ctx){r95_dump_snapshot("planner pre",&e->pre);r95_dump_snapshot("planner post",&e->post);}
        r95_dump_snapshot("failed context",&a);
        return;
    }
    if(!ctx){e->post=a;e->post_ready=1;}
    else if(e->post_ready&&e->post.hash==a.hash)r95_post_ok++;
    else if(++r95_post_bad<=3){
        app_log("r95 post-slice divergence serial=%lld",(long long)e->serial);
        r95_dump_snapshot("planner post",&e->post);r95_dump_snapshot("CPU post",&a);
    }
}
void r95_diag_report(void){
    app_log("r95 diagnostic packets=%u pre_match=%u pre_bad=%u post_match=%u post_bad=%u planner_errors=%u cpu_errors=%u",
        r95_packet_ok,r95_pre_ok,r95_pre_bad,r95_post_ok,r95_post_bad,r95_queue_bad[0],r95_queue_bad[1]);
}

unsigned r94_header_done;
extern int r90_record_header(unsigned id,int col,const unsigned *refs,int unsafe_col,
    int exact_col,unsigned exact_kind,int exact_target,int legacy);
extern void r114_header(unsigned serial,int poc,int frame_num);
extern int r156_header_wanted(unsigned serial);
extern void r156_header_extra(unsigned serial,unsigned slice,unsigned spatial,unsigned weight,
    unsigned build,unsigned supported,unsigned col_supported,unsigned l0,unsigned l1,
    unsigned unknown,const unsigned *refs);
int r90_plan_dpb(AVCodecContext *av,unsigned *live,unsigned limit){
    const H264Context *h=av->priv_data;
    memset(live,0,180*sizeof(*live));
    if(h->long_ref_count||h->short_ref_count<0||h->short_ref_count>5)return 0;
    for(int i=0;i<h->short_ref_count;i++){
        const H264Picture *p=h->short_ref[i];
        if(!p||!p->f||p->long_ref||p->f->pts<0||p->f->pts>=limit)return 0;
        int slot=r93_slot_for_pts(p->f->pts);if(slot<0)return 0;
        live[slot]=1;
    }
    return 1;
}
static int r90_header_only(H264Context *h){
    if(!h->nb_slice_ctx_queued)return 0;
    H264SliceContext *sl=h->slice_ctx;
    if(h->mb_width!=120||h->mb_height!=68||FIELD_OR_MBAFF_PICTURE(h)||
       h->pixel_shift||h->nb_slice_ctx_queued!=1||h->current_slice!=1||
       sl->first_mb_addr||sl->mb_x||sl->mb_y||h->avctx->active_thread_type||
       h->enable_er||!h->ps.sps||!h->ps.sps->direct_8x8_inference_flag||
       !h->cur_pic_ptr||!h->cur_pic_ptr->f)return AVERROR_INVALIDDATA;
    int id=r93_slot_for_pts(h->cur_pic_ptr->f->pts);
    if(id<0)return AVERROR_INVALIDDATA;
    unsigned refs[180]={0};
    int col=-1;
    if(sl->slice_type_nos==AV_PICTURE_TYPE_B&&sl->direct_spatial_mv_pred&&
       h->x264_build>33U&&sl->ref_count[1]&&sl->pwt.use_weight!=1){
        const H264Picture *p=sl->ref_list[1][0].parent;
        if(p&&!p->long_ref)col=r75_refid(sl,1,0);
        if(col>=0){
            for(unsigned l=0;l<2;l++)for(int j=0;j<sl->ref_count[l];j++){
                int ref=r75_refid(sl,l,j);
                if(ref<0||!r93_before(ref,id))return AVERROR_INVALIDDATA;
                refs[ref]=1;
            }
        }
    }
    int unsafe_col=!h->droppable&&sl->slice_type_nos==AV_PICTURE_TYPE_B&&
        (!sl->direct_spatial_mv_pred||h->x264_build<=33U);
    int exact_col=-1,exact_target=0,legacy=0;
    unsigned exact_kind=R149_NONE;
    if(r149_enabled){
        int b=sl->slice_type_nos==AV_PICTURE_TYPE_B;
        legacy=b&&h->x264_build<=33U;
        /* Scope exact path to the modern progressive envelope actually
         * validated by the pinned stock entropy/geometry oracle. */
        int exact_supported=r149_header_supported(h,sl);
        if(exact_supported&&b&&r149_col_header_supported(sl)){
            exact_col=r75_refid(sl,1,0);
            if(exact_col>=0){
                unsigned exact_refs[180]={0};
                for(unsigned l=0;l<2;l++)for(int j=0;j<sl->ref_count[l];j++){
                    int ref=r75_refid(sl,l,j);
                    if(ref<0||!r93_before(ref,id))exact_col=-1;
                    else exact_refs[ref]=1;
                }
                if(exact_col>=0){
                    if(!h->droppable)exact_kind=R149_BREF;
                    else{exact_target=1;memcpy(refs,exact_refs,sizeof refs);}
                }
            }
        }else if(r158_root_supported(h,sl))
            exact_kind=R149_ROOT;
    }
    r114_header((unsigned)h->cur_pic_ptr->f->pts+1,h->cur_pic_ptr->poc,h->cur_pic_ptr->frame_num);
    if(!r90_record_header(id,col,refs,unsafe_col,exact_col,exact_kind,exact_target,legacy))return AVERROR_INVALIDDATA;
    unsigned serial=(unsigned)h->cur_pic_ptr->f->pts+1;
    if(r156_header_wanted(serial)){
        unsigned unknown=0;memset(refs,0,sizeof refs);
        if(sl->list_count<0||sl->list_count>2)unknown++;
        else for(unsigned l=0;l<(unsigned)sl->list_count;l++){
            if(sl->ref_count[l]<0||sl->ref_count[l]>32){unknown++;continue;}
            for(int j=0;j<sl->ref_count[l];j++){
                int ref=r75_refid(sl,l,j);
                if(ref<0||ref>=180||!r93_before(ref,id))unknown++;
                else refs[ref]=1;
            }
        }
        r156_header_extra(serial,sl->slice_type_nos,!!sl->direct_spatial_mv_pred,
            sl->pwt.use_weight,h->x264_build,r158_exact_header_supported(h,sl),
            r149_col_header_supported(sl),sl->ref_count[0],sl->ref_count[1],unknown,refs);
    }
    h->postpone_filter=0;h->nb_slice_ctx_queued=0;
    h->mb_y=sl->mb_y=68;sl->mb_x=0;
    return 0;
}
int __real_ff_h264_execute_decode_slices(H264Context *h);
int __wrap_ff_h264_execute_decode_slices(H264Context *h)
{
    if(h->avctx==__atomic_load_n(&r90_plan_ctx,__ATOMIC_ACQUIRE))return r90_header_only(h);
    if(h->avctx==__atomic_load_n(&r94_header_ctx,__ATOMIC_ACQUIRE)&&h->nb_slice_ctx_queued){
        /* Maintain the CPU decoder's original picture/POC/SEI history without
         * entropy decoding a non-reference picture assigned to MVD. */
        H264SliceContext *sl=h->slice_ctx;
        if(!h->droppable||h->mb_width!=120||h->mb_height!=68||
           FIELD_OR_MBAFF_PICTURE(h)||h->pixel_shift||h->nb_slice_ctx_queued!=1||
           h->current_slice!=1||sl->first_mb_addr||sl->mb_x||sl->mb_y||
           h->avctx->active_thread_type||h->enable_er||r94_header_done)
            return AVERROR_INVALIDDATA;
        r94_header_done=1;
        h->postpone_filter=0;h->nb_slice_ctx_queued=0;
        h->mb_y=sl->mb_y=68;sl->mb_x=0;
        return 0;
    }
    if(!r66_bypass||!h->nb_slice_ctx_queued)return __real_ff_h264_execute_decode_slices(h);
    H264SliceContext *sl=h->slice_ctx;
    const char *why=h->mb_width!=120||h->mb_height!=68?"geometry":
        FIELD_OR_MBAFF_PICTURE(h)?"field/mbaff":h->pixel_shift?"bitdepth":
        h->nb_slice_ctx_queued!=1?"queued slices":h->current_slice!=1?"slice count":
        sl->first_mb_addr||sl->mb_x||sl->mb_y?"slice origin":
        h->avctx->active_thread_type?"thread type":h->enable_er?"error resilience":
        !h->ps.sps?"missing SPS":!h->ps.sps->direct_8x8_inference_flag?"direct8x8":
        (sl->slice_type_nos==AV_PICTURE_TYPE_B&&(!sl->direct_spatial_mv_pred||h->x264_build<=33U)&&
         !((r63_import||r149_ref_current||r149_target_current)&&
           h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE)))?"direct mode":NULL;
    if(why){
        av_log(h->avctx,AV_LOG_ERROR,"r103 slice guard=%s type=%d spatial=%d build=%u import=%d droppable=%d\n",
            why,sl->slice_type_nos,sl->direct_spatial_mv_pred,h->x264_build,!!r63_import,h->droppable);
        r63_import_error=1;return AVERROR_INVALIDDATA;
    }
    if(sl->slice_type_nos==AV_PICTURE_TYPE_B)r66_spatial_checked++;
    if(r149_ref_current){
        int b=sl->slice_type_nos==AV_PICTURE_TYPE_B;
        int col=b?r149_exact_col(sl):-1;
        H264Picture *p=h->cur_pic_ptr;
        int id=p&&p->f?r93_slot_for_pts(p->f->pts):-1;
        if(!r149_cpu_header_ok(h,sl)||h->droppable||r63_import||id<0||
           (!b&&sl->slice_type_nos!=AV_PICTURE_TYPE_I&&sl->slice_type_nos!=AV_PICTURE_TYPE_P)||
           (b&&col<0)||!r149_ref_matches(id,col,b)){
            av_log(h->avctx,AV_LOG_ERROR,"r149 exact reference owner refused id=%d col=%d\n",id,col);
            r63_import_error=1;return AVERROR_INVALIDDATA;
        }
        /* Stock entropy and complete FFmpeg MB/ref/MV writes; no geometry
         * or reconstruction for the reference the MVD still decodes. */
        r106_active=0;
        int rc=__real_ff_h264_execute_decode_slices(h);
        if(rc<0||r63_import_error||r69_mbs!=8160||!r67_save(p,NULL)){
            r63_import_error=1;return rc<0?rc:AVERROR_INVALIDDATA;
        }
        r67_cache[id].exact=r67_cache[id].full=1;
        r63_import_mbs=r69_mbs;return 0;
    }
    if(!r63_import){
        if(r67_variant>=2&&!r67_prepare(h,sl)){r63_import_error=1;return AVERROR_INVALIDDATA;}
        if(r73_mode==1){
            if(r75_mode){
                int64_t id=h->cur_pic_ptr->f->pts;
                if(id<0||id>=180)return AVERROR_INVALIDDATA;
                for(unsigned l=0;l<2;l++)for(int j=0;j<sl->ref_count[l];j++){
                    int ref=r75_refid(sl,l,j);if(ref<0)return AVERROR_INVALIDDATA;
                    r75_refs_for[id][ref]=1;
                }
            }
            h->postpone_filter=0;h->nb_slice_ctx_queued=0;
            h->mb_y=sl->mb_y=68;sl->mb_x=0;
            return 0;
        }
        if(r75_mode==2&&r78_mode&&!r78_slice(sl)){r63_import_error=1;return AVERROR_INVALIDDATA;}
        int eligible=!r149_target_current&&r69_mode==3&&r73_mode==2&&r75_mode==2&&r78_mode==2&&
            h->avctx==__atomic_load_n(&r95_cpu_ctx,__ATOMIC_ACQUIRE)&&h->droppable&&
            sl->slice_type_nos==AV_PICTURE_TYPE_B&&h->ps.sps->chroma_format_idc==1&&
            h->ps.sps->bit_depth_luma==8&&!h->pixel_shift;
        r106_active=eligible&&h->ps.pps->cabac;
        if(eligible&&!h->ps.pps->cabac)r106_cavlc_pictures++;
        if(r106_active)r106_cabac_hash=2166136261u;
        int rc=__real_ff_h264_execute_decode_slices(h);
        if(r106_active&&rc>=0){
            r106_pictures++;r106_mbs+=r69_mbs;
            if(r106_verify){
                r106_cabac_hash=r69_mix(r106_cabac_hash,sl->cabac_state,sizeof sl->cabac_state);
                uint32_t v[5]={(uint32_t)h->cur_pic_ptr->f->pts,r69_digest[0],r69_digest[1],r69_digest[2],r106_cabac_hash};
                r106_verify_hash=r69_mix(r106_verify_hash,v,sizeof v);
            }
        }
        r106_active=0;
        r67_active=NULL;r67_col=NULL;r133_view=NULL;r114_pending_slot=-1;
        return rc;
    }
    H264Picture *p=h->cur_pic_ptr;AVFrame *f=p?p->f:NULL;
    why=(!r66_hw&&r73_mode!=1&&r73_mode!=2)?"hardware metadata":
        !r65_fused?"fused disabled":h->droppable?"droppable reference":
        !f?"missing frame":f->format!=AV_PIX_FMT_YUV420P?"pixel format":
        f->linesize[0]<1920||f->linesize[1]<960||f->linesize[2]<960?"stride":
        !f->data[0]||!f->data[1]||!f->data[2]?"planes":!p->mb_type?"mb type":
        !p->motion_val[0]||!p->motion_val[1]?"motion arrays":
        !p->ref_index[0]||!p->ref_index[1]?"reference arrays":NULL;
    if(why){
        av_log(h->avctx,AV_LOG_ERROR,"r103 reference guard=%s type=%d spatial=%d\n",why,sl->slice_type_nos,sl->direct_spatial_mv_pred);
        r63_import_error=1;return AVERROR_INVALIDDATA;
    }
    uint64_t t=svcGetSystemTick();
    if(r69_mode<2){r65_planar(f,r63_import);r65_copy+=svcGetSystemTick()-t;}
    t=svcGetSystemTick();
    if(!(r67_variant>=2?r67_save(p,r66_hw):r67_expand(h,p,r66_hw,r67_variant==1,-1))){
        av_log(h->avctx,AV_LOG_ERROR,"r103 reference guard=metadata save/expand\n");
        r63_import_error=1;return AVERROR_INVALIDDATA;
    }
    r66_state_ticks+=svcGetSystemTick()-t;
    memset(sl->mb,0,sizeof sl->mb);
    h->postpone_filter=0;h->nb_slice_ctx_queued=0;
    h->mb_y=sl->mb_y=68;sl->mb_x=0;
    r63_import_mbs=8160;r66_bypassed++;
    return 0;
}
/* 140 bytes per macroblock, raster order: type u32, two sets of
 * four signed ref indices, then two lists of 16 (x,y) int16 vectors.
 * Export only after complete, error-free single-threaded decode. */
int r65_export_meta(AVCodecContext *av,unsigned id,const char *path)
{
    H264Context *h=av->priv_data;H264Picture *p=h->cur_pic_ptr;
    if(!p||!p->f||p->f->pts!=id||h->mb_width!=120||h->mb_height!=68||
       !p->mb_type||!p->ref_index[0]||!p->ref_index[1]||
       !p->motion_val[0]||!p->motion_val[1])return 0;
    uint8_t *buf=malloc(8160u*140);if(!buf)return 0;
    for(unsigned y=0;y<68;y++)for(unsigned x=0;x<120;x++){
        unsigned mb=y*h->mb_stride+x,b=h->mb2b_xy[mb];
        uint8_t *d=buf+(y*120+x)*140;
        memcpy(d,&p->mb_type[mb],4);
        for(unsigned l=0;l<2;l++){
            memcpy(d+4+4*l,p->ref_index[l]+4*mb,4);
            for(unsigned r=0;r<4;r++)
                memcpy(d+12+l*64+r*16,p->motion_val[l]+b+r*h->b_stride,16);
        }
    }
    FILE *f=fopen(path,"wb");int ok=0;
    if(f){ok=fwrite(buf,140,8160,f)==8160;if(fclose(f))ok=0;}
    free(buf);return ok;
}

void __real_ff_h264_hl_decode_mb(const H264Context*,H264SliceContext*);
void __wrap_ff_h264_hl_decode_mb(const H264Context *h,H264SliceContext *sl)
{
    if(!r63_import){
        if(r69_mode){
            if(!r149_ref_current&&r75_mode==2){
                if(r78_mode){
                    if(r78_mode==1){
                        unsigned a=r75_intra,b=r75_clamp;
                        r75_record(h,sl);r75_intra=a;r75_clamp=b;
                    }
                    int sample=r106_active&&vp_r108_enable&&!r106_verify&&((r69_mbs&63)==(r109_mode?r109_offset:0))&&(!r109_mode||sl->mb_x!=119);
                    uint64_t r106_t=r106_active&&(r106_verify||sample)?svcGetSystemTick():0;
                    r132_mv_sample=r132_mode&&sample;
                    if(!r78_record(h,sl))r63_import_error=1;
                    r132_mv_sample=0;
                    if(r106_t){if(sample){r108_geom_sample+=svcGetSystemTick()-r106_t;r108_geom_n++;}else r106_geom_ticks+=svcGetSystemTick()-r106_t;}
                }else r75_record(h,sl);
            }
            r69_record(h,sl);
            if(r69_mode>=2){
                /* Preserve non-pixel bookkeeping normally done by hl_decode.
                 * Coefficients are cleared before each entropy decode;
                 * loop filtering is disabled by the test caller. */
                r149_no_pixels(h,sl);
                return;
            }
        }
        if(!r65_profile){__real_ff_h264_hl_decode_mb(h,sl);return;}
        uint64_t t=svcGetSystemTick();
        __real_ff_h264_hl_decode_mb(h,sl);
        r65_recon+=svcGetSystemTick()-t;r65_recon_calls++;return;
    }
    if(h->mb_width!=120||h->mb_height!=68||FIELD_OR_MBAFF_PICTURE(h)||
       h->pixel_shift||!h->cur_pic_ptr||!h->cur_pic_ptr->f){
        r63_import_error=1;return;
    }
    if(!r63_import_mbs){
        AVFrame *f=h->cur_pic_ptr->f;
        if(f->format!=AV_PIX_FMT_YUV420P||f->linesize[0]<1920||
           f->linesize[1]<960||f->linesize[2]<960||
           !f->data[0]||!f->data[1]||!f->data[2]){
            r63_import_error=1;return;
        }
        uint64_t t=svcGetSystemTick();
        if(r65_fused)r65_planar(f,r63_import);
        else {
        for(unsigned y=0;y<1088;y++)
            memcpy(f->data[0]+y*f->linesize[0],r63_import+y*1920,1920);
        const uint8_t *uv=r63_import+1920u*1088u;
        for(unsigned y=0;y<544;y++){
            uint8_t *u=f->data[1]+y*f->linesize[1],*v=f->data[2]+y*f->linesize[2];
            for(unsigned x=0;x<960;x++){u[x]=uv[y*1920+2*x];v[x]=uv[y*1920+2*x+1];}
        }
        }
        if(r65_profile)r65_copy+=svcGetSystemTick()-t;
    }
    /* The bypassed inverse transform normally clears the residuals.
     * Single-thread r63 progressive raster fixture only. */
    if (sl->mb_x == h->mb_width - 1 && sl->mb_y == h->mb_height - 1)
        memset(sl->mb, 0, sizeof(sl->mb));
    r63_import_mbs++;
}
