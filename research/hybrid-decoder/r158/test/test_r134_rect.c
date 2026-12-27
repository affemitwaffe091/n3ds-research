#include "r134_rect.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static float clamp(float x,float hi){return x<.5f?.5f:x>hi-.5f?hi-.5f:x;}
static unsigned rng(void){static unsigned v=0x5ca4b316;v^=v<<13;v^=v>>17;v^=v<<5;return v;}
int main(void){
    unsigned count=0,skip=0;uint16_t *ind=malloc(8190*6*sizeof *ind);assert(ind);
    assert(r134_indices(ind,8190)&&!r134_indices(ind,8191)&&ind[8190*6-1]==32758);
    for(unsigned i=0;i<8190;i++){unsigned b=4*i;assert(ind[6*i]==b&&ind[6*i+1]==b+1&&ind[6*i+2]==b+2&&ind[6*i+3]==b+1&&ind[6*i+4]==b+3&&ind[6*i+5]==b+2);}
    free(ind);
    for(unsigned i=0;i<500000;i++){
        r75_rect r={0};r.x=rng()%480;r.y=rng()%272;r.w=1+rng()%(480-r.x);r.h=1+rng()%(272-r.y);
        r.k.a=rng()%180;r.k.b=rng()%180;r.k.w=rng()%65;
        for(unsigned j=0;j<2;j++){r.k.dx[j]=(i%7==0?0:(int16_t)rng());r.k.dy[j]=(i%11==0?0:(int16_t)rng());}
        unsigned pass=i&1;r134_vertex v[4];int got=r134_rect_pack(&r,pass,v);
        if(r.y>=270||(pass&&r.k.w==64)){assert(got==0);skip++;continue;}
        assert(got==1);count++;
        for(unsigned j=0;j<4;j++){
            unsigned a=j&1?r.x+r.w:r.x,b=j&2?fminf(r.y+r.h,270):r.y;
            float u=a*800.f/480.f,c=b*224.f/272.f;
            float dx=r.k.dx[pass]*(800.f/7680.f),dy=r.k.dy[pass]*(224.f/4352.f);
            float su=(r.k.dx[pass]?clamp(u+dx,800):u)/1024.f,sv=1-(r.k.dy[pass]?clamp(c+dy,224):c)/256.f;
            float x=v[j].q[0]*(800.f/480.f),y=v[j].q[1]*(224.f/272.f);
            float u2=x+(clamp(x+v[j].q[2]*(800.f/7680.f),800)-x)*v[j].m[0];
            float v2=y+(clamp(y+v[j].q[3]*(224.f/4352.f),224)-y)*v[j].m[1];
            assert(fabsf(su-u2/1024.f)<.000001f&&fabsf(sv-(1-v2/256.f))<.000001f);
            unsigned alpha=pass?(unsigned)((64-r.k.w)/64.f*255.f+.5f):255;
            assert(v[j].m[2]==(int16_t)alpha);
        }
    }
    r134_vertex o[4];r75_rect bad={.x=480,.w=1,.h=1};assert(r134_rect_pack(&bad,0,o)==-1);
    bad=(r75_rect){.w=1,.h=1,.k={.a=180}};assert(r134_rect_pack(&bad,0,o)==-1);
    bad=(r75_rect){.w=1,.h=1,.k={.w=65}};assert(r134_rect_pack(&bad,0,o)==-1);
    printf("r134 packed vertex oracle: %u accepted, %u cropped/opaque skips, 8190 indexed objects, exact alpha, float coords within 1e-6 (not FP24/physical)\n",count,skip);
}
