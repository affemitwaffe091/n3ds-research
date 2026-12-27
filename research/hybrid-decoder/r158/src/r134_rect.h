#ifndef ANI_R134_RECT_H
#define ANI_R134_RECT_H
#include "r75_motion.h"
#include <stddef.h>
/* Single interleaved buffer: two ordinary signed-short vec4 attributes,
 * no GSH, no external memory alias. Integer corners, motion and alpha are
 * owned until the GPU fence. 4 vertices + shared static index pattern. */
typedef struct {int16_t q[4],m[4];} r134_vertex;
_Static_assert(sizeof(r134_vertex)==16,"packed vertex stride");
static inline int r134_rect_pack(const r75_rect *r,unsigned pass,r134_vertex out[4]){
    if(!r||!out||pass>1||!r->w||!r->h||r->x+r->w>480||r->y+r->h>272||
       r->k.a>=180||r->k.b>=180||r->k.w>64)return -1;
    if(r->y>=270||(pass&&r->k.w==64))return 0;
    unsigned right=r->x+r->w,bottom=r->y+r->h;
    if(bottom>270)bottom=270;
    int16_t dx=r->k.dx[pass],dy=r->k.dy[pass];
    /* C2D_FloatToU8 rounds alpha (255*x+0.5). Integer equivalent
       for x=(64-weight)/64, exactly. */
    unsigned alpha=pass?((64u-r->k.w)*255u+32u)/64u:255u;
    r134_vertex a={{(int16_t)r->x,(int16_t)r->y,dx,dy},{dx!=0,dy!=0,(int16_t)alpha,0}};
    out[0]=out[1]=out[2]=out[3]=a;
    out[1].q[0]=out[3].q[0]=(int16_t)right;
    out[2].q[1]=out[3].q[1]=(int16_t)bottom;
    return 1;
}
static inline int r134_indices(uint16_t *out,unsigned count){
    if(!out||!count||count>8190)return 0;
    for(unsigned i=0;i<count;i++){
        unsigned b=4*i;uint16_t q[6]={b,b+1,b+2,b+1,b+3,b+2};
        for(unsigned j=0;j<6;j++)out[6*i+j]=q[j];
    }
    return 1;
}
#endif
