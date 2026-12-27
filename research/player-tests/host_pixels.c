#include <assert.h>
#include "system/util/extended_h264_input.h"
#include <stdio.h>
#include "system/util/extended_mvd_pixels.h"
int main(void)
{
    uint8_t riff[30]={'R','I','F','F',22,0,0,0,'W','E','B','P','V','P','8',' ',10,0,0,0,0x10,0,0,0x9d,1,0x2a,2,0,4,0};
    const uint8_t *p=riff;unsigned n=sizeof(riff);
    assert(ext_webp_payload(&p,&n)&&n==10&&p==riff+20&&ext_vp8_key(p,n,2,4));
    for(unsigned len=0;len<sizeof(riff);len++){p=riff;n=len;assert(!ext_webp_payload(&p,&n));}
    riff[15]='L';p=riff;n=sizeof(riff);assert(!ext_webp_payload(&p,&n));riff[15]=' ';
    riff[16]=255;p=riff;n=sizeof(riff);assert(!ext_webp_payload(&p,&n));riff[16]=10;
    uint8_t y[8]={16,16,50,50,100,100,235,235},uv[4]={128,128,128,128},a[32],b[32];
    ext_rgb_convert(a,y,uv,2,4,2,4,2,2,false,true);
    ext_rgb_convert(b,y,uv,2,4,2,4,2,2,true,true);
    assert(a[0]==255&&a[1]==0&&a[25]==255);
    for(unsigned row=0;row<4;row++)assert(!memcmp(a+row*8,b+(3-row)*8,8));
    uint8_t chroma[4]={16,240,240,16};
    memset(y,100,sizeof(y));
    ext_rgb_convert(a,y,chroma,2,4,2,4,2,2,false,true);
    ext_rgb_convert(b,y,chroma,2,4,2,4,2,2,true,true);
    for(unsigned row=0;row<4;row++)assert(!memcmp(a+row*8,b+(3-row)*8,8));
    uint8_t rgb565[32];
    ext_rgb_convert(rgb565,y,uv,2,4,4,4,2,2,false,false);
    for(unsigned row=0;row<4;row++)assert(!rgb565[row*8+4]&&!rgb565[row*8+5]&&!rgb565[row*8+6]&&!rgb565[row*8+7]);
    uint8_t avcc[]={1,66,0,30,255,225,0,2,0x67,1,1,0,2,0x68,2};
    uint8_t out[128];unsigned used=0,lengths=0;
    assert(ext_avcc(avcc,sizeof(avcc),out,sizeof(out),&used,&lengths)&&lengths==4&&used==10);
    for(unsigned i=0;i<sizeof(avcc);i++)assert(!ext_avcc(avcc,i,out,sizeof(out),&used,&lengths));
    uint8_t sample[]={0,0,0,2,0x65,7,0,0,0,2,6,8};
    bool vcl,idr;used=0;
    assert(ext_access_unit(sample,sizeof(sample),4,out,sizeof(out),&used,&vcl,&idr)&&vcl&&idr&&used==10);
    unsigned old=used;uint8_t normalized[128];used=0;
    assert(ext_access_unit(out,old,0,normalized,sizeof(normalized),&used,&vcl,&idr)&&used==old&&!memcmp(out,normalized,old));
    used=0;assert(!ext_access_unit(sample,sizeof(sample)-1,4,out,sizeof(out),&used,&vcl,&idr));
    bool seen[128]={0};
    for(unsigned y=0;y<8;y++)for(unsigned x=0;x<16;x++){unsigned i=ext_tile_offset(x,y,16);assert(i<128&&!seen[i]);seen[i]=true;}
    puts("PASS: H.264 AVCC/Annex B framing and tile layout");
    puts("PASS: strict RIFF, VP8 keyframe, RGB packing, padding, Y/UV reversal");
}
