#ifndef ANI_R133_PACKED_H
#define ANI_R133_PACKED_H
#include <stdint.h>
#include <string.h>
/* This is only the progressive, spatial-direct, 8x8-inference consumer
 * projection. No generic FFmpeg H264Picture layout or temporal fallback. */
enum {R133_INTRA=0,R133_16x16=1,R133_16x8=2,R133_8x16=3,R133_8x8=4,
      R133_SHAPE_MASK=7,R133_ZERO0=8};
/* FFmpeg 8.x H264Ref copies H264Picture.reference; the documented
 * delayed-output ownership bit (4) does not change progressive geometry.
 * Keep every other flag out of this intentionally restricted projection. */
static inline int r133_ref_is_frame(unsigned flags){return flags==3u||flags==7u;}
static inline uint32_t r133_be(const uint8_t *p){
    uint32_t v;memcpy(&v,p,4);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    return __builtin_bswap32(v);
#else
    return v;
#endif
}
static inline unsigned r133_near_zero(uint32_t v){
    unsigned x=(v>>18)&16383u,y=(v>>5)&8191u;
    return ((x+1u)&16383u)<=2u&&((y+1u)&8191u)<=2u;
}
static inline int r133_project_mb(const uint8_t *src,uint8_t *out){
    uint32_t a[16],rep[4],key[4];
    a[0]=r133_be(src);
    unsigned mode=a[0]&31;
    if(mode>1)return 0;
    if(!mode){*out=R133_INTRA;return 1;}
    for(unsigned j=1;j<16;j++)a[j]=r133_be(src+4*j);
    for(unsigned q=0;q<4;q++){
        unsigned ref=a[6+q]&31,slot=a[2+q]&31;
        if(ref>15||slot>15)return 0;
        key[q]=slot<<5|ref;
        rep[q]=a[4*q]>>5;
    }
    unsigned shape=R133_8x8,all=1;
    for(unsigned q=0;q<4;q++)
        all&=(((a[4*q+1]>>5)^rep[q])|((a[4*q+2]>>5)^rep[q])|((a[4*q+3]>>5)^rep[q]))==0;
    if(all){
        unsigned h=(rep[0]==rep[1]&&key[0]==key[1]&&rep[2]==rep[3]&&key[2]==key[3]);
        unsigned v=(rep[0]==rep[2]&&key[0]==key[2]&&rep[1]==rep[3]&&key[1]==key[3]);
        shape=h&&v?R133_16x16:h?R133_16x8:v?R133_8x16:R133_8x8;
    }
    static const unsigned sample[4]={0,5,10,15};
    for(unsigned q=0;q<4;q++)
        if((a[6+q]&31)==0&&r133_near_zero(a[sample[q]]))shape|=R133_ZERO0<<q;
    *out=(uint8_t)shape;
    return 1;
}
#endif
