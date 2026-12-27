#include "r137_yuv.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static unsigned off(unsigned x,unsigned y){return ((y/4)*240+x/8)*32+(y%4)*8+x%8;}
static void ref(uint8_t *dst,const uint8_t *src,unsigned w,unsigned h,unsigned pitch){
    unsigned n=pitch*h;
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<pitch;x++){
        unsigned a=x<w?x:w-1;
        dst[y*pitch+x]=src[off((a*1920+960)/w,(y*1088+544)/h)];
    }
    for(unsigned y=0;y<h/2;y++)for(unsigned x=0;x<pitch/2;x++){
        unsigned a=x<w/2?x:w/2-1;
        unsigned p=R137_RAW_Y+off(2*((a*960+480)/(w/2)),(y*544+272)/(h/2));
        dst[n+y*pitch/2+x]=src[p];dst[n+n/4+y*pitch/2+x]=src[p+1];
    }
}
static uint32_t rng(void){static uint32_t s=0x9ea81226;s^=s<<13;s^=s>>17;s^=s<<5;return s;}
int main(void){
    enum {MAX=R137_800_Y*3/2,S=32};
    uint8_t *src=malloc(R137_RAW_BYTES),*a=malloc(MAX+S),*b=malloc(MAX+S);assert(src&&a&&b);
    /* Independent random whole owned surface incl. padding; avoid
       alternating patterns that could hide a coordinate error. */
    for(unsigned i=0;i<R137_RAW_BYTES;i++)src[i]=(uint8_t)rng();
    memset(a,0x5a,MAX+S);memset(b,0x5a,MAX+S);
    ref(a,src,800,224,1024);r137_extract800(b,src);
    assert(!memcmp(a,b,MAX+S));
    memset(a,0x5a,MAX+S);memset(b,0x5a,MAX+S);
    ref(a,src,480,272,480);r137_extract480(b,src);
    assert(!memcmp(a,b,MAX+S));
    printf("r137 exact planar output: %u bytes 800x224 pitch1024, %u bytes 480x272 pitch480, all bytes/guards match\n",R137_800_Y*3/2,R137_480_Y*3/2);
    free(src);free(a);free(b);
}
