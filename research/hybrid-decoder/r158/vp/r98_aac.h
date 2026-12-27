#ifndef R98_AAC_H
#define R98_AAC_H
#include <stdint.h>
#include <string.h>
/* The actual local DSP backend supports ADTS LC, sf indexes 3..11,
 * exactly one 1024-sample block and <=2048 bytes. */
static inline int r98_rate_index(int rate){
    static const int rates[]={96000,88200,64000,48000,44100,32000,24000,22050,16000,12000,11025,8000};
    for(int i=3;i<12;i++)if(rates[i]==rate)return i;
    return -1;
}
static inline int r98_lc_asc(const uint8_t *asc,int n,int rate,int ch){
    int sf=r98_rate_index(rate);
    if(sf<0||ch<1||ch>2||!asc||n<2)return 0;
    /* AAC-LC GASpecificConfig: frameLengthFlag, dependsOnCoreCoder,
     * extensionFlag all zero. Reject explicit SBR and extended ASC. */
    if(asc[0]!=(0x10|(sf>>1))||asc[1]!=((sf&1)<<7|(ch<<3)))return 0;
    if(n==2)return 1;
    /* Common FFmpeg five-byte ASC carries syncExtensionType 0x2b7,
     * object type SBR and sbrPresentFlag=0, then padding. */
    return n==5&&asc[2]==0x56&&asc[3]==0xe5&&asc[4]==0x00;
}
static inline int r98_adts(const uint8_t *p,int n,int rate,int ch){
    int sf=r98_rate_index(rate);
    return sf>=0&&ch>=1&&ch<=2&&p&&n>=7&&n<=2048&&p[0]==255&&(p[1]&0xf6)==0xf0&&
        n>((p[1]&1)?7:9)&&(p[2]>>6)==1&&((p[2]>>2)&15)==sf&&
        (((p[2]&1)<<2)|(p[3]>>6))==ch&&!(p[6]&3)&&
        (((p[3]&3)<<11)|(p[4]<<3)|(p[5]>>5))==n;
}
static inline int r98_frame(uint8_t *out,const uint8_t *p,int n,int rate,int ch,int raw){
    if(r98_adts(p,n,rate,ch)){memcpy(out,p,n);return n;}
    /* A sync-looking but invalid ADTS header is never rewrapped. */
    if(!raw||!p||n<1||n>2041||(n>=2&&p[0]==255&&(p[1]&0xf6)==0xf0))return 0;
    int sf=r98_rate_index(rate);
    if(sf<0||ch<1||ch>2)return 0;
    unsigned len=n+7;
    uint8_t h[7]={255,0xf1,0x40|(sf<<2)|(ch>>2),((ch&3)<<6)|(len>>11),len>>3,(len<<5)|31,0xfc};
    memcpy(out,h,7);memcpy(out+7,p,n);return len;
}
#endif
