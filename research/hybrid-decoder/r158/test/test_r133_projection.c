#include "r133_packed.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void store(uint8_t *b,unsigned i,uint32_t u){
    b[4*i]=u>>24;b[4*i+1]=u>>16;b[4*i+2]=u>>8;b[4*i+3]=u;
}
static uint32_t read_word(const uint8_t *p){
    return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];
}
static int sign(unsigned v,unsigned bits){
    unsigned m=1u<<(bits-1),mask=2*m-1;
    return (int)(v&mask)-(v&m?(int)(2*m):0);
}
static int reference(const uint8_t *src,uint8_t *out){
    static const unsigned scan[16]={0,1,4,5,2,3,6,7,8,9,12,13,10,11,14,15};
    uint32_t a[16],key[16];int x[16],y[16],ref[4];
    for(unsigned i=0;i<16;i++)a[i]=read_word(src+i*4);
    if((a[0]&31)>1)return 0;
    if(!(a[0]&31)){*out=0;return 1;}
    for(unsigned q=0;q<4;q++){ref[q]=a[6+q]&31;if(ref[q]>15||(a[2+q]&31)>15)return 0;}
    for(unsigned j=0;j<16;j++){
        unsigned q=scan[j],part=(q/8)*2+(q%4)/2;
        key[q]=(a[2+part]&31)<<5|(a[6+part]&31);
        x[q]=sign(a[j]>>18,14);y[q]=sign((a[j]>>5)&8191,13);
    }
    unsigned uniform=1,hor=1,vert=1;
    for(unsigned q=0;q<16;q++){
        unsigned r=q>=8?8:0,t=q%4>=2?2:0;
        uniform&=key[q]==key[0]&&x[q]==x[0]&&y[q]==y[0];
        hor&=key[q]==key[r]&&x[q]==x[r]&&y[q]==y[r];
        vert&=key[q]==key[t]&&x[q]==x[t]&&y[q]==y[t];
    }
    unsigned shape=uniform?1:hor?2:vert?3:4;
    for(unsigned q=0;q<4;q++){
        unsigned r=(q&1)*3+(q>>1)*12;
        if(ref[q]==0&&abs(x[r])<=1&&abs(y[r])<=1)shape|=8u<<q;
    }
    *out=(uint8_t)shape;return 1;
}
static uint32_t rand32(void){
    static uint32_t state=0x63ac1002;
    state^=state<<13;state^=state>>17;state^=state<<5;return state;
}
int main(void){
    unsigned shape[5]={0},rejected=0;
    for(unsigned trial=0;trial<250000;trial++){
        uint32_t a[16],rep[4],keys[4];uint8_t bytes[64],x=0x5a,y=0x5a;
        unsigned style=trial%8;
        for(unsigned j=0;j<4;j++)rep[j]=(trial%7==0?((rand32()%3-1)&16383)<<18|((rand32()%3-1)&8191)<<5:rand32()&~31u);
        for(unsigned j=0;j<4;j++)keys[j]=(rand32()%16)<<5|(rand32()%3?0:rand32()%16);
        if(style==1){rep[1]=rep[2]=rep[3]=rep[0];keys[1]=keys[2]=keys[3]=keys[0];}
        if(style==2){rep[1]=rep[0];rep[3]=rep[2];keys[1]=keys[0];keys[3]=keys[2];}
        if(style==3){rep[2]=rep[0];rep[3]=rep[1];keys[2]=keys[0];keys[3]=keys[1];}
        for(unsigned j=0;j<16;j++)a[j]=(style<=4?rep[j/4]:rand32()&~31u);
        a[0]|=style==0?0:style==7?2:1;
        for(unsigned q=0;q<4;q++){
            a[2+q]|=style==6&&trial%16==6?31:keys[q]>>5;
            a[6+q]|=style==6&&trial%16==14?31:keys[q]&31;
        }
        for(unsigned j=0;j<16;j++)store(bytes,j,a[j]);
        int p=r133_project_mb(bytes,&x),r=reference(bytes,&y);
        assert(p==r);
        if(p){assert(x==y);shape[x&7]++;}else {assert(x==0x5a&&y==0x5a);rejected++;}
    }
    for(unsigned j=0;j<5;j++)assert(shape[j]);
    printf("compact projection oracle exact: 250000 MBs, %u guarded refusals, shapes %u/%u/%u/%u/%u\n",rejected,shape[0],shape[1],shape[2],shape[3],shape[4]);
}
