#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
/* Adapted from Ani3DS src/r137_yuv.h, d2b4a97: separable native-tile
 * addressing, center sampling and four-byte packed stores.
 * Generalized to raster NV12 and arbitrary visible progressive dimensions.
 * The decoder's padded surface is never modified. */
typedef struct {
    unsigned w,h,aw,ah,sw,sh;
    unsigned lx[800],ly[240],cx[400],cy[120];
} Ani_present_plan;
static inline unsigned ani_center(unsigned i,unsigned src,unsigned dst){
    return ((2*i+1)*src)/(2*dst);
}
static inline unsigned ani_x(unsigned x,bool tiled){
    return tiled?(x/8)*32+x%8:x;
}
static inline unsigned ani_y(unsigned y,unsigned pitch,bool tiled){
    return tiled?(y/4)*pitch*4+(y%4)*8:y*pitch;
}
static inline void ani_store4(uint8_t*d,const uint8_t*s,unsigned a,unsigned b,unsigned c,unsigned e){
    uint32_t v=s[a]|(uint32_t)s[b]<<8|(uint32_t)s[c]<<16|(uint32_t)s[e]<<24;
    memcpy(d,&v,4);
}
static inline void ani_present_size(Ani_present_plan*p,unsigned w,unsigned h,unsigned display){
    unsigned lw=400,lh=240;
    if(w*lh>=h*lw)lh=lw*h/w;else lw=lh*w/h;
    unsigned dw=lw*(display==800?2:1);
    p->w=(dw<w?dw:w)&~1u;p->h=(lh<h?lh:h)&~1u;
    if(p->w<2)p->w=2;
    if(p->h<2)p->h=2;
    p->aw=(p->w+15)&~15u;p->ah=(p->h+15)&~15u;
    p->sw=w;p->sh=h;
}
static inline void ani_present_map(Ani_present_plan*p,unsigned ys,unsigned us,bool tiled){
    for(unsigned x=0;x<p->w;x++)p->lx[x]=ani_x(ani_center(x,p->sw,p->w),tiled);
    for(unsigned y=0;y<p->h;y++)p->ly[y]=ani_y(ani_center(y,p->sh,p->h),ys,tiled);
    for(unsigned x=0;x<p->w/2;x++)p->cx[x]=ani_x(2*ani_center(x,p->sw/2,p->w/2),tiled);
    for(unsigned y=0;y<p->h/2;y++)p->cy[y]=ani_y(ani_center(y,p->sh/2,p->h/2),us,tiled);
}
static inline void ani_present_extract(const Ani_present_plan*p,uint8_t*dst,const uint8_t*y,const uint8_t*uv){
    for(unsigned j=0;j<p->h;j++){
        const uint8_t*s=y+p->ly[j];uint8_t*d=dst+j*p->aw;
        unsigned i=0;
        for(;i+4<=p->w;i+=4)ani_store4(d+i,s,p->lx[i],p->lx[i+1],p->lx[i+2],p->lx[i+3]);
        for(;i<p->w;i++)d[i]=s[p->lx[i]];
        memset(d+p->w,d[p->w-1],p->aw-p->w);
    }
    for(unsigned j=p->h;j<p->ah;j++)memcpy(dst+j*p->aw,dst+(p->h-1)*p->aw,p->aw);
    dst+=p->aw*p->ah;
    for(unsigned j=0;j<p->h/2;j++){
        const uint8_t*s=uv+p->cy[j];uint8_t*d=dst+j*p->aw;
        for(unsigned i=0;i<p->w/2;i++){unsigned a=p->cx[i];d[2*i]=s[a];d[2*i+1]=s[a+1];}
        for(unsigned i=p->w;i<p->aw;i+=2){d[i]=d[p->w-2];d[i+1]=d[p->w-1];}
    }
    for(unsigned j=p->h/2;j<p->ah/2;j++)memcpy(dst+j*p->aw,dst+(p->h/2-1)*p->aw,p->aw);
}
