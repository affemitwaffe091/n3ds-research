#ifndef ANI_R131F_RING_H
#define ANI_R131F_RING_H
enum { R131F_RING_SLOTS=2 };
/* Caller holds pool lock. Only allocated slots are available. */
static inline int r131f_claim(unsigned available,unsigned *busy){
    for(int i=0;i<R131F_RING_SLOTS;i++)if((available&(1u<<i))&&!(*busy&(1u<<i))){
        *busy|=1u<<i;return i;
    }
    return -1;
}
static inline int r131f_release(unsigned *busy,int slot){
    if(slot<0||slot>=R131F_RING_SLOTS||!(*busy&(1u<<slot)))return 0;
    *busy&=~(1u<<slot);return 1;
}
#endif
