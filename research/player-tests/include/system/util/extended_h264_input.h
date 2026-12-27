#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
/* Portable, bounded AVCDecoderConfigurationRecord and access-unit framing. */
static inline bool ext_nal_append(uint8_t *out,unsigned cap,unsigned *used,const uint8_t *p,unsigned n)
{
    if(!n || *used>cap || cap-*used<3 || n>cap-*used-3 || (p[0]&128)) return false;
    out[*used]=0;out[*used+1]=0;out[*used+2]=1;
    memcpy(out+*used+3,p,n);*used+=n+3;return true;
}
static inline bool ext_avcc(const uint8_t *p,unsigned n,uint8_t *out,unsigned cap,unsigned *used,unsigned *length_bytes)
{
    if(n<7 || p[0]!=1) return false;
    *length_bytes=(p[4]&3)+1;
    unsigned pos=6,count=p[5]&31;*used=0;
    for(unsigned type=7;type<=8;type++){
        if(!count) return false;
        while(count--){
            if(n-pos<2)return false;
            unsigned len=((unsigned)p[pos]<<8)|p[pos+1];pos+=2;
            if(!len||len>n-pos||(p[pos]&31)!=type||!ext_nal_append(out,cap,used,p+pos,len))return false;
            pos+=len;
        }
        if(type==7){if(pos==n)return false;count=p[pos++];}
    }
    return true; /* optional AVC extension fields are not submitted */
}
static inline unsigned ext_start(const uint8_t *p,unsigned n,unsigned pos,unsigned *prefix)
{
    for(;pos<n && n-pos>=3;pos++){
        if(!p[pos]&&!p[pos+1]){
            if(p[pos+2]==1){*prefix=3;return pos;}
            if(n-pos>=4&&!p[pos+2]&&p[pos+3]==1){*prefix=4;return pos;}
        }
    }
    *prefix=0;return n;
}
static inline bool ext_access_unit(const uint8_t *p,unsigned n,unsigned lengths,uint8_t *out,unsigned cap,unsigned *used,bool *vcl,bool *idr)
{
    *vcl=*idr=false;unsigned pos=0, prefix=0;
    if(!n||lengths>4)return false;
    if(!lengths && ext_start(p,n,0,&prefix)!=0)return false;
    while(pos<n){
        unsigned len=0;
        if(lengths){
            if(n-pos<lengths)return false;
            for(unsigned k=0;k<lengths;k++)len=(len<<8)|p[pos++];
            if(!len||len>n-pos)return false;
        }else{
            unsigned start=ext_start(p,n,pos,&prefix);
            if(start!=pos||!prefix)return false;
            pos+=prefix;unsigned next=ext_start(p,n,pos,&prefix);len=next-pos;
            if(!len)return false;
        }
        unsigned type=p[pos]&31;
        if(type==1||type==5)*vcl=true;
        if(type==5)*idr=true;
        /* Progressive AVC only: reject partitioned slices and extension VCL. */
        if(!type||(type>=2&&type<=4)||type>=13)return false;
        if(!ext_nal_append(out,cap,used,p+pos,len))return false;
        pos+=len;
    }
    return true;
}
static inline unsigned ext_tile_offset(unsigned x,unsigned y,unsigned stride)
{
    return (y/4)*stride*4+(x/8)*32+(y%4)*8+x%8;
}
