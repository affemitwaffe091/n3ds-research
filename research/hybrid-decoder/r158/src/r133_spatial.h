#ifndef ANI_R133_SPATIAL_H
#define ANI_R133_SPATIAL_H
/* Restricted progressive spatial-direct predictor, derived from FFmpeg
 * h264_direct.c, Copyright (c) 2003 Michael Niedermayer; LGPL-2.1-or-later.
 * Identity/geometry/colocation and
 * 8x8-inference checks belong to the owning wrapper. It reads no picture
 * arrays: the shape and four near-zero flags were projected from the
 * exact same owned packed MVD macroblock before releasing that snapshot.
 */
static inline void r133_spatial(H264SliceContext *sl,int *mb_type,uint8_t col)
{
    const int is_b8x8=IS_8X8(*mb_type);
    unsigned sub=MB_TYPE_L0L1;
    int ref[2];uint32_t mv[2];
    for(int l=0;l<2;l++){
        int a=sl->ref_cache[l][scan8[0]-1],b=sl->ref_cache[l][scan8[0]-8];
        int c=sl->ref_cache[l][scan8[0]-8+4];
        const int16_t *C=sl->mv_cache[l][scan8[0]-8+4];
        if(c==PART_NOT_AVAILABLE){c=sl->ref_cache[l][scan8[0]-8-1];C=sl->mv_cache[l][scan8[0]-8-1];}
        ref[l]=(int)FFMIN3((unsigned)a,(unsigned)b,(unsigned)c);
        if(ref[l]>=0){
            const int16_t *A=sl->mv_cache[l][scan8[0]-1],*B=sl->mv_cache[l][scan8[0]-8];
            int matches=(a==ref[l])+(b==ref[l])+(c==ref[l]);
            mv[l]=matches>1?pack16to32(mid_pred(A[0],B[0],C[0]),mid_pred(A[1],B[1],C[1])):
                a==ref[l]?AV_RN32A(A):b==ref[l]?AV_RN32A(B):AV_RN32A(C);
        }else{
            int mask=~(MB_TYPE_L0<<(2*l));
            ref[l]=-1;mv[l]=0;
            if(!is_b8x8)*mb_type&=mask;
            sub&=mask;
        }
    }
    if(ref[0]<0&&ref[1]<0){
        ref[0]=ref[1]=0;
        if(!is_b8x8)*mb_type|=MB_TYPE_L0L1;
        sub|=MB_TYPE_L0L1;
    }
    const int collapse=~(MB_TYPE_8x8|MB_TYPE_16x8|MB_TYPE_8x16|MB_TYPE_P1L0|MB_TYPE_P1L1);
    if(!(is_b8x8|mv[0]|mv[1])){
        for(int l=0;l<2;l++){
            fill_rectangle(&sl->ref_cache[l][scan8[0]],4,4,8,(uint8_t)ref[l],1);
            fill_rectangle(&sl->mv_cache[l][scan8[0]],4,4,8,0,4);
        }
        *mb_type=(*mb_type&collapse)|MB_TYPE_16x16|MB_TYPE_DIRECT2;
        return;
    }
    unsigned shape=col&R133_SHAPE_MASK;
    sub|=MB_TYPE_16x16|MB_TYPE_DIRECT2;
    if(!is_b8x8&&(shape==R133_INTRA||shape==R133_16x16))
        *mb_type|=MB_TYPE_16x16|MB_TYPE_DIRECT2;
    else if(!is_b8x8&&(shape==R133_16x8||shape==R133_8x16))
        *mb_type|=MB_TYPE_DIRECT2|(shape==R133_16x8?MB_TYPE_16x8:MB_TYPE_8x16);
    else *mb_type|=MB_TYPE_8x8;
    if(IS_16X16(*mb_type)){
        for(int l=0;l<2;l++){
            fill_rectangle(&sl->ref_cache[l][scan8[0]],4,4,8,(uint8_t)ref[l],1);
            fill_rectangle(&sl->mv_cache[l][scan8[0]],4,4,8,(col&R133_ZERO0)&&ref[l]<=0?0:mv[l],4);
        }
    }else{
        unsigned n=0;
        for(unsigned i=0;i<4;i++){
            if(is_b8x8&&!IS_DIRECT(sl->sub_mb_type[i]))continue;
            sl->sub_mb_type[i]=sub;
            unsigned zero=(col&(R133_ZERO0<<i))!=0;
            for(int l=0;l<2;l++){
                fill_rectangle(&sl->mv_cache[l][scan8[i*4]],2,2,8,zero&&ref[l]==0?0:mv[l],4);
                fill_rectangle(&sl->ref_cache[l][scan8[i*4]],2,2,8,(uint8_t)ref[l],1);
            }
            n+=zero;
        }
        if(!is_b8x8&&!(n&3))*mb_type=(*mb_type&collapse)|MB_TYPE_16x16|MB_TYPE_DIRECT2;
    }
}
#endif
