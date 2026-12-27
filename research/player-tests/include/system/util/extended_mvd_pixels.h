#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
static inline uint32_t ext_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
/* Deliberately accept only the simple, lossy RIFF layout. No alpha/animation/VP8L. */
static inline bool ext_webp_payload(const uint8_t **data, unsigned *n)
{
    const uint8_t *p=*data;
    if(*n<20 || memcmp(p,"RIFF",4) || memcmp(p+8,"WEBPVP8 ",8) ||
        ext_le32(p+4)!=*n-8) return false;
    uint32_t len=ext_le32(p+16);
    if(len<10 || len>*n-20 || *n-20-len!=(len&1)) return false;
    *data=p+20;*n=len;return true;
}
static inline bool ext_vp8_key(const uint8_t *p,unsigned n,unsigned w,unsigned h)
{
    return n>=10 && !(p[0]&1) && p[3]==0x9d && p[4]==1 && p[5]==0x2a &&
        (unsigned)(p[6]|((p[7]&0x3f)<<8))==w &&
        (unsigned)(p[8]|((p[9]&0x3f)<<8))==h;
}
static inline unsigned ext_clip(int x){return x<0?0u:x>255?255u:(unsigned)x;}
static inline unsigned ext_row(unsigned row,unsigned rows,bool flip)
{
    return flip?rows-1-row:row;
}
static inline void ext_rgb_convert(uint8_t *out,const uint8_t *y,const uint8_t *uv,
    unsigned w,unsigned h,unsigned aw,unsigned ah,unsigned ys,unsigned us,bool flip,bool abgr)
{
    memset(out,0,aw*ah*(abgr?4u:2u));
    for(unsigned row=0;row<h;row++){
        const uint8_t *l=y+ext_row(row,h,flip)*ys;
        const uint8_t *c=uv+ext_row(row/2,h/2,flip)*us;
        for(unsigned x=0;x<w;x++){
            int u=(int)c[x&~1u]-128,v=(int)c[(x&~1u)+1]-128,lum=298*((int)l[x]-16);
            unsigned r=ext_clip((lum+409*v+128)>>8),g=ext_clip((lum-100*u-208*v+128)>>8),b=ext_clip((lum+516*u+128)>>8);
            unsigned pos=row*aw+x;
            if(abgr){out[4*pos]=255;out[4*pos+1]=b;out[4*pos+2]=g;out[4*pos+3]=r;}
            else {uint16_t val=(uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));memcpy(out+2*pos,&val,2);}
        }
    }
}
