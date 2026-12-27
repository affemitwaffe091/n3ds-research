#ifndef ANI_R153_CAPTURE_H
#define ANI_R153_CAPTURE_H
#include "r149_plan.h"
enum { R153_CAPTURE_OFF=0,R153_CAPTURE_UNSAFE=1,R153_CAPTURE_FULL_QA=2 };
/* The existing ordinary spatial planner must use the same classification
 * as the conservative raw-capture omission. Unknown never grants omission. */
static inline int r153_ordinary_col_allowed(unsigned unsafe_col){return !unsafe_col;}
static inline int r153_capture_allowed(unsigned mode,unsigned serial,
                                       const r149_node *n,unsigned unsafe_col){
    if(!serial||!n||serial!=n->serial||!n->exact)return 0;
    if(n->kind!=R149_ROOT&&n->kind!=R149_BREF)return 0;
    if(mode==R153_CAPTURE_FULL_QA)return 1;
    return mode==R153_CAPTURE_UNSAFE&&n->kind==R149_BREF&&!r153_ordinary_col_allowed(unsafe_col);
}
#endif
