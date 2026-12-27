#ifndef R97_AAC_H
#define R97_AAC_H
#include <stdint.h>
/* QA: exactly one 48 kHz mono LC ADTS AU. Never infer sample count for
 * arbitrary compressed audio, HE-AAC, raw MP4, or multiple raw blocks. */
static inline int r97_aac_frame(const uint8_t *p,int n){
    return p&&n>=7&&n<=2048&&p[0]==255&&(p[1]&0xf6)==0xf0&&
        n>((p[1]&1)?7:9)&&(p[2]>>6)==1&&((p[2]>>2)&15)==3&&
        !(p[2]&1)&&(p[3]>>6)==1&&!(p[6]&3)&&
        (((p[3]&3)<<11)|(p[4]<<3)|(p[5]>>5))==n;
}
#endif
