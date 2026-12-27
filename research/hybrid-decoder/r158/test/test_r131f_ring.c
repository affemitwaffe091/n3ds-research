#include <assert.h>
#include "r131f_ring.h"
#include "packet_budget.h"
int main(void){
 unsigned busy=0;
 assert(r131f_claim(3,&busy)==0);
 assert(r131f_claim(3,&busy)==1);
 assert(r131f_claim(3,&busy)==-1);
 assert(r131f_release(&busy,0));assert(!r131f_release(&busy,0));
 assert(r131f_claim(3,&busy)==0);assert(r131f_release(&busy,1));assert(r131f_release(&busy,0));
 assert(!busy);assert(r131f_claim(2,&busy)==1);assert(r131f_claim(2,&busy)==-1);
 assert(r131f_near_limit(20*VP_MIB,1444*1024,0,1));
 assert(!r131f_near_limit(20*VP_MIB,2*VP_MIB,0,1));
 assert(!r131f_near_limit(20*VP_MIB,0,2*VP_MIB,1));
 assert(!r131f_near_limit(27*VP_MIB,0,0,1));
}
