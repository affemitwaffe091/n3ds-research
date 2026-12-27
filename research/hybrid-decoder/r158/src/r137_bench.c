/* Owned synthetic padded YUV extraction benchmark; no MVD/service
 * ownership or quality-default change. Compare exact old sampling loops
 * to factored periodic 800 / grouped 480 extraction. */
#include <3ds.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "r137_yuv.h"
extern void app_log(const char *fmt,...);
static unsigned off(unsigned x,unsigned y){return ((y/4)*240+x/8)*32+(y%4)*8+x%8;}
static unsigned xx[800],yy[272],ux[400],uy[136];
static void setup(unsigned w,unsigned h){
    for(unsigned x=0;x<w;x++)xx[x]=off((x*1920+960)/w,0);
    for(unsigned y=0;y<h;y++)yy[y]=off(0,(y*1088+544)/h);
    for(unsigned x=0;x<w/2;x++)ux[x]=off(2*((x*960+480)/(w/2)),0);
    for(unsigned y=0;y<h/2;y++)uy[y]=off(0,(y*544+272)/(h/2));
}
static void old800(uint8_t *dst,const uint8_t *src){
    uint8_t *yd=dst,*ud=dst+R137_800_Y,*vd=ud+R137_800_Y/4;
    for(unsigned y=0;y<224;y++){
        const uint8_t *s=src+yy[y];
        for(unsigned x=0;x<800;x+=4){
            yd[x]=s[xx[x]];yd[x+1]=s[xx[x+1]];yd[x+2]=s[xx[x+2]];yd[x+3]=s[xx[x+3]];
        }
        memset(yd+800,yd[799],224);yd+=1024;
    }
    src+=R137_RAW_Y;
    for(unsigned y=0;y<112;y++){
        const uint8_t *s=src+uy[y];
        for(unsigned x=0;x<400;x++){unsigned a=ux[x];ud[x]=s[a];vd[x]=s[a+1];}
        memset(ud+400,ud[399],112);memset(vd+400,vd[399],112);ud+=512;vd+=512;
    }
}
static void old480(uint8_t *dst,const uint8_t *src){
    uint8_t *yd=dst,*ud=dst+R137_480_Y,*vd=ud+R137_480_Y/4;
    for(unsigned y=0;y<272;y++){
        const uint8_t *s=src+y*7680+16;uint16_t *d=(uint16_t*)yd;
        for(unsigned x=0;x<240;x++,s+=32)*d++=(uint16_t)(s[2]|(s[6]<<8));
        yd+=480;
    }
    src+=R137_RAW_Y;
    for(unsigned y=0;y<136;y++){
        const uint8_t *s=src+y*7680+16;
        for(unsigned x=0;x<240;x++,s+=32){*ud++=s[4];*vd++=s[5];}
    }
}
static double ms(u64 t){return t*1000.0/SYSCLOCK_ARM11;}
int r137_yuv_probe(void){
    enum {MAX=R137_800_Y*3/2,G=64};
    uint8_t *src=linearAlloc(R137_RAW_BYTES),*a=linearAlloc(MAX+G),*b=linearAlloc(MAX+G);
    int ok=0;
    if(!src||!a||!b)goto out;
    uint32_t v=0x12837af2;
    for(unsigned i=0;i<R137_RAW_BYTES;i++){
        v^=v<<13;v^=v>>17;v^=v<<5;src[i]=(uint8_t)v;
    }
    if(R_FAILED(GSPGPU_FlushDataCache(src,R137_RAW_BYTES)))goto out;
    static const unsigned order[]={0,1,1,0,1,0,0,1};
    for(unsigned k=0;k<2;k++){
        unsigned w=k?480:800,h=k?272:224,n=(k?R137_480_Y:R137_800_Y)*3/2;
        setup(w,h);memset(a,0x5a,MAX+G);
        if(k)old480(a,src);else old800(a,src);
        for(unsigned i=0;i<sizeof order/sizeof order[0];i++){
            memset(b,0x5a,MAX+G);u64 t=svcGetSystemTick();
            if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,R137_RAW_BYTES)))goto out;
            u64 cold=svcGetSystemTick()-t;t=svcGetSystemTick();
            if(k){if(order[i])r137_extract480(b,src);else old480(b,src);}
            else{if(order[i])r137_extract800(b,src);else old800(b,src);}
            u64 elapsed=svcGetSystemTick()-t;
            int same=!memcmp(a,b,MAX+G);
            app_log("r137 extraction width=%u arm=%u optimized=%u bytes=%u exact=%d source_invalidate_ms=%.3f extract_ms=%.3f",w,i,order[i],n,same,ms(cold),ms(elapsed));
            if(!same)goto out;
        }
    }
    ok=1;
out:
    if(src)linearFree(src);
    if(a)linearFree(a);
    if(b)linearFree(b);
    app_log("r137 isolated synthetic extraction pass=%d",ok);
    return ok;
}
