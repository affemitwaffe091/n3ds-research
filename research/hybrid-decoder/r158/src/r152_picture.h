#ifndef ANI_R152_PICTURE_H
#define ANI_R152_PICTURE_H
/* Exact progressive stock FFmpeg H264Picture source projection. Only with
 * full owned entropy metadata; caller must validate identity and guards. */
#include "r133_packed.h"
static inline int r152_picture_project(const H264Context *h,const H264Picture *p,unsigned x,unsigned y,uint8_t *o){
    if(!p||!o||!p->mb_type||!p->motion_val[0]||!p->motion_val[1]||!p->ref_index[0]||!p->ref_index[1]||
       x>=120||y>=68||h->mb_width!=120||h->mb_height!=68||p->mbaff||p->field_picture||
       p->long_ref||h->x264_build<=33U||!h->ps.sps||!h->ps.sps->direct_8x8_inference_flag)return 0;
    unsigned mb=x+y*h->mb_stride,t=p->mb_type[mb],b=h->mb2b_xy[mb],shape;
    if(IS_INTERLACED(t))return 0;
    if(IS_INTRA(t)){*o=R133_INTRA;return 1;}
    if(IS_16X16(t))shape=R133_16x16;
    else if(IS_16X8(t))shape=R133_16x8;
    else if(IS_8X16(t))shape=R133_8x16;
    else if(IS_8X8(t))shape=R133_8x8;
    else return 0;
    for(unsigned q=0;q<4;q++){
        unsigned l=0;int r=p->ref_index[0][mb*4+q];
        if(r<0){l=1;r=p->ref_index[1][mb*4+q];}
        if(r==0){
            unsigned i=b+(q&1)*3u+(q>>1)*3u*h->b_stride;
            const int16_t *mv=p->motion_val[l][i];
            if(mv[0]>=-1&&mv[0]<=1&&mv[1]>=-1&&mv[1]<=1)shape|=R133_ZERO0<<q;
        }
    }
    *o=(uint8_t)shape;return 1;
}
#endif
