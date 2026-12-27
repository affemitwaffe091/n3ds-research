#ifndef ANI_R149_ENTROPY_H
#define ANI_R149_ENTROPY_H
/* Included with the pinned FFmpeg H264Context declarations. These are
 * exactly the stock entropy/no-pixel bookkeeping and header restrictions,
 * shared by the standalone real-FFmpeg oracle and native runtime. */
#include "r133_packed.h"
static inline int r149_header_common(const H264Context *h,const H264SliceContext *sl){
    return h->mb_width==120&&h->mb_height==68&&!FIELD_OR_MBAFF_PICTURE(h)&&
        !h->pixel_shift&&h->nb_slice_ctx_queued==1&&h->current_slice==1&&
        !sl->first_mb_addr&&!sl->mb_x&&!sl->mb_y&&!h->avctx->active_thread_type&&
        !h->enable_er&&h->x264_build>33U&&h->ps.sps&&h->ps.sps->chroma_format_idc==1&&
        h->ps.sps->bit_depth_luma==8&&h->ps.sps->direct_8x8_inference_flag&&
        sl->ref_count[0]>=0&&sl->ref_count[0]<=32&&sl->ref_count[1]>=0&&sl->ref_count[1]<=32;
}
/* Explicit weights change pixel prediction, not the stock P-slice
 * entropy-derived motion metadata. Only allow them for non-disposable
 * P roots: target rendering and B-reference guards remain unchanged. */
static inline int r149_header_supported(const H264Context *h,const H264SliceContext *sl){
    return r149_header_common(h,sl)&&sl->pwt.use_weight!=1;
}
static inline int r158_root_supported(const H264Context *h,const H264SliceContext *sl){
    return !h->droppable&&r149_header_common(h,sl)&&
        (sl->slice_type_nos==AV_PICTURE_TYPE_P||
         (sl->slice_type_nos==AV_PICTURE_TYPE_I&&sl->pwt.use_weight!=1));
}
static inline int r158_exact_header_supported(const H264Context *h,const H264SliceContext *sl){
    return r149_header_supported(h,sl)||r158_root_supported(h,sl);
}
static inline int r149_col_header_supported(const H264SliceContext *sl){
    if(!sl->ref_count[1])return 0;
    const H264Picture *p=sl->ref_list[1][0].parent;
    return p&&p->f&&!p->long_ref&&!p->mbaff&&!p->field_picture&&
        r133_ref_is_frame(sl->ref_list[1][0].reference);
}
static inline void r149_coeff_clear(H264SliceContext *sl){
    memset(sl->mb,0,sizeof sl->mb);memset(sl->mb_luma_dc,0,sizeof sl->mb_luma_dc);
}
static inline void r149_no_pixels(const H264Context *h,H264SliceContext *sl){
    h->list_counts[sl->mb_xy]=sl->list_count;
    sl->mb_linesize=sl->linesize;sl->mb_uvlinesize=sl->uvlinesize;
}
#endif
