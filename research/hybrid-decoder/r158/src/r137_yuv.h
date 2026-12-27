#ifndef ANI_R137_YUV_H
#define ANI_R137_YUV_H
#include <stdint.h>
#include <string.h>
enum {R137_RAW_Y=1920*1088,R137_RAW_BYTES=R137_RAW_Y*3/2,R137_800_Y=1024*224,R137_480_Y=480*272};
static inline unsigned r137_row(unsigned y){return (y/4)*7680+(y%4)*8;}
static inline void r137_store4(uint8_t *d,const uint8_t *s,unsigned a,unsigned b,unsigned c,unsigned e){
    uint32_t v=s[a]|(uint32_t)s[b]<<8|(uint32_t)s[c]<<16|(uint32_t)s[e]<<24;
    memcpy(d,&v,4);
}
static inline void r137_chroma4(uint8_t *u,uint8_t *v,const uint8_t *s,unsigned a,unsigned b,unsigned c,unsigned e){
    r137_store4(u,s,a,b,c,e);r137_store4(v,s,a+1,b+1,c+1,e+1);
}
/* Exact existing r117 800x224 center sampling, 1024 pitch. Horizontal
 * source coordinate phase repeats after 20 pixels (48 source pixels
 * or six native tiles); no per-pixel lookup or allocation. */
static inline void r137_extract800(uint8_t *dst,const uint8_t *src){
    uint8_t *yd=dst,*ud=dst+R137_800_Y,*vd=ud+R137_800_Y/4;
    for(unsigned y=0;y<224;y++){
        const uint8_t *s=src+r137_row((y*1088+544)/224);
        uint8_t *d=yd;
        for(unsigned g=0;g<40;g++,s+=192,d+=20){
            r137_store4(d+0,s,1,3,6,32);
            r137_store4(d+4,s,34,37,39,66);
            r137_store4(d+8,s,68,70,97,99);
            r137_store4(d+12,s,102,128,130,133);
            r137_store4(d+16,s,135,162,164,166);
        }
        memset(yd+800,yd[799],224);yd+=1024;
    }
    src+=R137_RAW_Y;
    for(unsigned y=0;y<112;y++){
        const uint8_t *s=src+r137_row((y*544+272)/112);
        uint8_t *u=ud,*v=vd;
        for(unsigned g=0;g<20;g++,s+=384,u+=20,v+=20){
            r137_chroma4(u+0,v+0,s,2,6,36,64);
            r137_chroma4(u+4,v+4,s,68,98,102,132);
            r137_chroma4(u+8,v+8,s,160,164,194,198);
            r137_chroma4(u+12,v+12,s,228,256,260,290);
            r137_chroma4(u+16,v+16,s,294,324,352,356);
        }
        memset(ud+400,ud[399],112);memset(vd+400,vd[399],112);
        ud+=512;vd+=512;
    }
}
/* Same exact 4:1 padded center sample as established r117 mode6,
 * four native tiles at once. All writes remain planar YUV420. */
static inline void r137_extract480(uint8_t *dst,const uint8_t *src){
    uint8_t *yd=dst,*ud=dst+R137_480_Y,*vd=ud+R137_480_Y/4;
    for(unsigned y=0;y<272;y++){
        const uint8_t *s=src+y*7680+16;uint8_t *d=yd;
        for(unsigned g=0;g<60;g++,s+=128,d+=8){
            r137_store4(d,s,2,6,34,38);
            r137_store4(d+4,s,66,70,98,102);
        }
        yd+=480;
    }
    src+=R137_RAW_Y;
    for(unsigned y=0;y<136;y++){
        const uint8_t *s=src+y*7680+16;uint8_t *u=ud,*v=vd;
        for(unsigned g=0;g<60;g++,s+=128,u+=4,v+=4)
            r137_chroma4(u,v,s,4,36,68,100);
        ud+=240;vd+=240;
    }
}
#endif
