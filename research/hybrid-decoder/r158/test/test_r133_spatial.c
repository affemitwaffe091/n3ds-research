#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdalign.h>
#include <string.h>
#include <assert.h>
#include "r133_packed.h"
#include "stock-defs.h"
#define FFMIN(a,b) ((a)<(b)?(a):(b))
#define FFMIN3(a,b,c) FFMIN(FFMIN((a),(b)),(c))
#define FFABS(a) abs(a)
#define PART_NOT_AVAILABLE -2
#define FRAME_MBAFF(h) 0
#define av_assert2(x) assert(x)
static unsigned pack16to32(unsigned a,unsigned b){return(a&65535)|(b<<16);}
static uint32_t AV_RN32A(const void*p){uint32_t x;memcpy(&x,p,4);return x;}
#define AV_ZERO32(p) memset((p),0,4)
static int mid_pred(int a,int b,int c){return a<b?(b<c?b:(a<c?c:a)):(a<c?a:(b<c?c:b));}
static void fill_rectangle(void *p,int w,int h,int stride,uint32_t v,int size){
    for(int y=0;y<h;y++)for(int x=0;x<w;x++)memcpy((uint8_t*)p+(stride*y+x)*size,&v,(unsigned)size);
}
typedef struct {int direct_8x8_inference_flag;} SPS;
typedef struct {uint32_t *mb_type;int16_t(*motion_val[2])[2];int8_t *ref_index[2];int long_ref;} H264Picture;
typedef struct {struct {const SPS *sps;} ps;int b_stride,mb_stride;unsigned x264_build;unsigned *mb2b_xy;} H264Context;
typedef struct {H264Picture *parent;int reference;} H264Ref;
typedef struct {
    int mb_xy,mb_y,mb_x,col_parity,col_fieldoff,ref_count[2];
    H264Ref ref_list[2][1];
    alignas(16) int16_t mv_cache[2][5*8][2];
    alignas(8) int8_t ref_cache[2][5*8];
    uint16_t sub_mb_type[4];
} H264SliceContext;
static void await_reference_mb_row(const H264Context*h,H264Ref*r,int y){(void)h;(void)r;(void)y;}
#include "stock-predictor.h"
#include "r133_spatial.h"
static uint32_t rng(void){static uint32_t x=0x66356ab2;x^=x<<13;x^=x>>17;x^=x<<5;return x;}
static unsigned rand4(void){return rng()&3;}
static int sext(unsigned x,unsigned bits){return (int)(x&((1u<<bits)-1))-(x&(1u<<(bits-1))?(1<<(bits)):0);}
static uint32_t mvword(unsigned trial){static const int x[]={-8192,-8191,-2,-1,0,1,2,8190,8191},y[]={-4096,-4095,-2,-1,0,1,2,4094,4095};
    return ((uint32_t)x[(trial+rng())%9]&16383)<<18|((uint32_t)y[(trial+rng())%9]&8191)<<5;}
int main(void){
    const SPS sps={1};unsigned mb2b=0;H264Context h={{&sps},4,1,164,&mb2b};
    unsigned hits[5]={0},masks=0;
    for(unsigned t=0;t<300000;t++){
        uint32_t a[16],qmv[4],key[4],type;uint8_t packed[64],col=0;
        int8_t refs[2][4];int16_t mvs[2][16][2];unsigned style=t%6;
        H264Picture p={&type,{mvs[0],mvs[1]},{refs[0],refs[1]},0};
        H264SliceContext s={0},v,held;
        for(unsigned q=0;q<4;q++){qmv[q]=mvword(t);key[q]=(rng()%16)<<5|(rng()%4?0:rng()%16);}
        if(style==1){qmv[1]=qmv[2]=qmv[3]=qmv[0];key[1]=key[2]=key[3]=key[0];}
        if(style==2){qmv[1]=qmv[0];qmv[3]=qmv[2];key[1]=key[0];key[3]=key[2];}
        if(style==3){qmv[2]=qmv[0];qmv[3]=qmv[1];key[2]=key[0];key[3]=key[1];}
        for(unsigned j=0;j<16;j++)a[j]=style==5?mvword(t):qmv[j/4];
        a[0]|=style!=0;
        for(unsigned q=0;q<4;q++){a[2+q]|=key[q]>>5;a[6+q]|=key[q]&31;}
        for(unsigned j=0;j<16;j++){
            packed[4*j]=a[j]>>24;packed[4*j+1]=a[j]>>16;packed[4*j+2]=a[j]>>8;packed[4*j+3]=a[j];
        }
        assert(r133_project_mb(packed,&col));
        /* Build independent stock col-picture tables, shape from raster
           equalities, not from projection; exact sparse L1 has ref=-1. */
        static const unsigned raster[16]={0,1,4,5,2,3,6,7,8,9,12,13,10,11,14,15};
        int u=1,hor=1,vert=1;uint32_t k[16];
        for(unsigned q=0;q<4;q++){refs[0][q]=style?(int)(key[q]&31):-1;refs[1][q]=-1;}
        for(unsigned j=0;j<16;j++){
            unsigned i=raster[j],q=i/8*2+(i%4)/2;k[i]=key[q];
            mvs[0][i][0]=sext(a[j]>>18,14);mvs[0][i][1]=sext(a[j]>>5,13);
            mvs[1][i][0]=1234;mvs[1][i][1]=-4321;
        }
        for(unsigned i=0;i<16;i++){
            #define EQ(j) (k[i]==k[j]&&mvs[0][i][0]==mvs[0][j][0]&&mvs[0][i][1]==mvs[0][j][1])
            u&=EQ(0);hor&=EQ(i>=8?8:0);vert&=EQ(i%4>=2?2:0);
            #undef EQ
        }
        type=style==0?MB_TYPE_INTRA16x16:(u?MB_TYPE_16x16:hor?MB_TYPE_16x8:vert?MB_TYPE_8x16:MB_TYPE_8x8)|MB_TYPE_L0;
        hits[col&R133_SHAPE_MASK]++;
        s.ref_list[1][0]=(H264Ref){&p,3};s.ref_count[0]=s.ref_count[1]=5;
        for(unsigned l=0;l<2;l++)for(unsigned i=0;i<40;i++){
            s.ref_cache[l][i]=(int)(rng()%7)-2;
            s.mv_cache[l][i][0]=(t%9)?(int16_t)rng():0;s.mv_cache[l][i][1]=(t%9)?(int16_t)rng():0;
        }
        unsigned direct=rand4()|rand4()<<2;
        for(unsigned i=0;i<4;i++)s.sub_mb_type[i]=(direct&(1u<<i))?MB_TYPE_DIRECT2:MB_TYPE_L0|MB_TYPE_8x8;
        int mt=t&1?MB_TYPE_8x8:MB_TYPE_L0L1;
        v=s;held=s;held.ref_list[1][0].reference=7;int mt2=mt,mt_held=mt;
        pred_spatial_direct_motion(&h,&s,&mt);
        pred_spatial_direct_motion(&h,&held,&mt_held);
        assert(mt==mt_held);
        assert(!memcmp(s.ref_cache,held.ref_cache,sizeof s.ref_cache));
        assert(!memcmp(s.mv_cache,held.mv_cache,sizeof s.mv_cache));
        assert(!memcmp(s.sub_mb_type,held.sub_mb_type,sizeof s.sub_mb_type));
        r133_spatial(&v,&mt2,col);
        assert(mt==mt2);
        assert(!memcmp(s.ref_cache,v.ref_cache,sizeof s.ref_cache));
        assert(!memcmp(s.mv_cache,v.mv_cache,sizeof s.mv_cache));
        assert(!memcmp(s.sub_mb_type,v.sub_mb_type,sizeof s.sub_mb_type));
        masks|=1u<<direct;
    }
    for(unsigned i=0;i<5;i++)assert(hits[i]);
    assert(masks==65535);
    printf("stock FFmpeg spatial direct differential exact: 300000 MBs each flags=3 and=7, all refs/MVs/types/subtypes incl all direct masks, shapes %u/%u/%u/%u/%u\n",hits[0],hits[1],hits[2],hits[3],hits[4]);
}
