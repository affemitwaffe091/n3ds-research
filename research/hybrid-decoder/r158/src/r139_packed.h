#ifndef R139_PACKED_H
#define R139_PACKED_H
#include "r133_packed.h"
/* The 27-bit packed motion word is only compared for equality when
 * finding shape. Mask in native byte order, use wire bytes for the four
 * reference/slot keys, swap only selected near-zero words. No layout or
 * col-cache change. This is a private experiment, not selected. */
static inline uint32_t r139_native(const uint8_t *p){uint32_t v;memcpy(&v,p,4);return v;}
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define R139_MOTION_MASK 0xe0ffffffu
#else
#define R139_MOTION_MASK 0xffffffe0u
#endif
static inline int r139_project_mb(const uint8_t *s,uint8_t *out){
    unsigned mode=s[3]&31;
    if(mode>1)return 0;
    if(!mode){*out=R133_INTRA;return 1;}
    uint32_t rep[4],key[4],different=0;
    unsigned zero=0;
    for(unsigned q=0;q<4;q++){
        unsigned ref=s[4*(6+q)+3]&31,slot=s[4*(2+q)+3]&31;
        if(ref>15||slot>15)return 0;
        key[q]=(slot<<5)|ref;
        const uint8_t *p=s+16*q;
        uint32_t a=r139_native(p),b=r139_native(p+4),c=r139_native(p+8),d=r139_native(p+12);
        rep[q]=a&R139_MOTION_MASK;
        different|=((a^b)|(a^c)|(a^d))&R139_MOTION_MASK;
        if(!ref&&r133_near_zero(r133_be(p+4*q)))zero|=R133_ZERO0<<q;
    }
    unsigned shape=R133_8x8;
    if(!different){
        unsigned h=rep[0]==rep[1]&&key[0]==key[1]&&rep[2]==rep[3]&&key[2]==key[3];
        unsigned v=rep[0]==rep[2]&&key[0]==key[2]&&rep[1]==rep[3]&&key[1]==key[3];
        shape=h&&v?R133_16x16:h?R133_16x8:v?R133_8x16:R133_8x8;
    }
    *out=(uint8_t)(shape|zero);return 1;
}
#undef R139_MOTION_MASK
#endif
