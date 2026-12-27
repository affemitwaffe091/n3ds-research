#include "lab_completion.h"
int lc_start(lab_completion*c,uint32_t seq){
 if(!c||!seq||(c->state!=LC_IDLE&&c->state!=LC_SAFE&&c->state!=LC_NORMAL))return 0;
 c->sequence=seq;c->last_status=0;c->state=LC_ACTIVE;return 1;
}
int lc_sample(lab_completion*c,uint32_t seq,uint32_t status,int timeout){
 if(!c||c->state!=LC_ACTIVE)return 0;
 c->last_status=status;
 if(seq!=c->sequence||timeout||(status&0x7e000u)){c->state=LC_QUARANTINE;return 0;}
 if(status==0x1100u){c->state=LC_OBSERVED;return 1;}
 return 0;
}
int lc_ack_and_fence(lab_completion*c,uint32_t ack,int (*fence)(void*),void*ctx){
 if(!c||c->state!=LC_OBSERVED)return 0;
 if(ack||!fence||!fence(ctx)){c->state=LC_QUARANTINE;return 0;}
 c->state=LC_SAFE;return 1;
}
int lc_recover(lab_completion*c,int (*fence)(void*),void*ctx){
 if(!c||c->state!=LC_QUARANTINE||!fence||!fence(ctx))return 0;
 c->state=LC_SAFE;return 1;
}
int lc_releasable(const lab_completion*c){return c&&(c->state==LC_IDLE||c->state==LC_SAFE||c->state==LC_NORMAL);}
