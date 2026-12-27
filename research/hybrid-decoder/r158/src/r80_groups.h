#ifndef R80_GROUPS_H
#define R80_GROUPS_H
#include "r75_motion.h"
/* The first pass writes disjoint opaque rectangles. The second pass
 * blends over those same rectangles. Only the order WITHIN a pass
 * can change. Independent texture bins avoid comparing texture pairs. */
enum { R80_LIMIT=8190, R80_REFS=180 };
typedef struct {
    uint16_t order[2][R80_LIMIT];
    unsigned count[2];
} r80_groups;

static int r80_group(r80_groups *g,const r75_rect *rect,unsigned n,
                     const unsigned has[R80_REFS]){
    if(!n||n>R80_LIMIT)return 0;
    unsigned next[2][R80_REFS]={{0}};
    for(unsigned i=0;i<n;++i){
        const r75_key *k=&rect[i].k;
        if(k->a>=R80_REFS||k->b>=R80_REFS||k->w>64||!has[k->a]||!has[k->b])return 0;
        ++next[0][k->a];
        if(k->w<64)++next[1][k->b];
    }
    for(unsigned l=0;l<2;l++){
        unsigned total=0;
        for(unsigned j=0;j<R80_REFS;j++){
            unsigned freq=next[l][j];
            next[l][j]=total;
            total+=freq;
        }
        g->count[l]=total;
    }
    for(unsigned i=0;i<n;++i){
        const r75_key *k=&rect[i].k;
        g->order[0][next[0][k->a]++]=i;
        if(k->w<64)g->order[1][next[1][k->b]++]=i;
    }
    return 1;
}
#endif
