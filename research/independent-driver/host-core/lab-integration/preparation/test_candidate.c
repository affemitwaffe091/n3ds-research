#include "candidate.h"
#define BIT(n) (UINT32_C(1) << (n))
#include "../../reference/hantro_g1_regs.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
 const uint32_t bus=0x21000000u;
 g1_config base={0},dep={0},guard;
 assert(base_config(bus,14911,&base));
 assert(dependent_config(bus,7612,&dep));
 assert(!(base.reg[G1_REG_DEC_CTRL0/4]&G1_REG_DEC_CTRL0_MVC_E));
 assert(dep.reg[G1_REG_DEC_CTRL0/4]&G1_REG_DEC_CTRL0_MVC_E);
 assert(base.reg[G1_REG_ADDR_DST/4]==bus+BASE_PICTURE);
 assert(dep.reg[G1_REG_ADDR_DST/4]==bus+DEP_PICTURE);
 assert(dep.reg[G1_REG_ADDR_DIR_MV/4]==bus+DEP_PICTURE+PIXELS);
 assert(dep.reg[G1_REG_ADDR_STR/4]==bus+DEP_STREAM);
 assert(dep.reg[G1_REG_ADDR_QTABLE/4]==bus+DEP_AUX);
 assert(dep.reg[G1_REG_VALID_REF/4]==(1u<<16));
 for(unsigned i=0;i<16;i++)assert(dep.reg[G1_REG_ADDR_REF(i)/4]==bus+BASE_PICTURE);
 memset(&guard,0x55,sizeof guard);g1_config unchanged=guard;
 assert(!dependent_config(bus,7611,&guard));
 assert(!memcmp(&guard,&unchanged,sizeof guard));
 assert(!dependent_config(bus+1,7612,&guard));
 assert(!dependent_config(LAB_FCRAM_END,7612,&guard));
 assert(!dependent_config(LAB_FCRAM_END-ARENA_BYTES+4096,7612,&guard));
 assert(!dependent_config(LAB_FCRAM_START-4096,7612,&guard));
 assert(!base_config(LAB_FCRAM_END-ARENA_BYTES+4096,14911,&guard));
 assert(dependent_config(0x29232000u,7612,&guard));
 assert(base_config(0x29232000u,14911,&guard));
 assert(guard.reg[G1_REG_ADDR_DST/4]==0x29232000u+BASE_PICTURE);
 assert(dependent_config(LAB_FCRAM_END-ARENA_BYTES,7612,&guard));
 assert(!base_config(bus,14910,&guard));
 assert(!dependent_config(bus,7612,NULL));
 puts("PASS: fixed MVC candidate layout, bounds and rejected inputs");
 puts("Host-only register preparation; no DMA or decoder execution");
}
