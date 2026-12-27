#ifndef ANI_R131_GEOMETRY_H
#define ANI_R131_GEOMETRY_H
#include "r75_motion.h"
/* Four vertices and six u16 indices per image. Keep one object for the
 * subtitle; 16380*4=65520 fits the linked Citro2D index representation. */
enum { R131C_OBJECTS=16380, R131C_VIDEO_OBJECTS=16379,
       R131C_OVERFLOW_SLOTS=2, R131C_GEOM_EMPTY=1, R131C_GEOM_RANGE=2,
       R131C_GEOM_MB=4, R131C_GEOM_LIMIT=8 };
typedef struct {unsigned opaque,blend,objects;} r131c_draw_count;
static inline unsigned r131c_predicate(unsigned n,unsigned native,unsigned complex,unsigned fast_limit){
    return (!n?R131C_GEOM_EMPTY:0)|(n>R75_MAXRECT?R131C_GEOM_RANGE:0)|
        (native>8160||complex>8160||native+complex!=8160?R131C_GEOM_MB:0)|
        (n>fast_limit?R131C_GEOM_LIMIT:0);
}
static inline r131c_draw_count r131c_draws(const r75_rect *r,unsigned n){
    r131c_draw_count d={0};
    for(unsigned i=0;i<n;i++)if(r[i].y<270){
        d.opaque++;d.blend+=r[i].k.w<64;
    }
    d.objects=d.opaque+d.blend;return d;
}
/* Only the CPU producer owns these tickets. A consumer releases all
 * storage for a job by publishing head after drawing/skipping it. */
static inline int r131c_ticket_live(unsigned ticket,unsigned head,unsigned tail){
    return ticket-head<tail-head;
}
#endif
