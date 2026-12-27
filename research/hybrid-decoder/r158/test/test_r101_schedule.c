#include "../src/r101_schedule.h"
#include "../vp/mvd_packet_limit.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    r101_history h={0};
    for(unsigned i=0;i<1000;i++){r101_expire(&h);r101_record(&h,0);}
    assert(h.count==48&&h.assisted==0);
    unsigned n=0;
    for(unsigned i=0;i<48;i++){r101_expire(&h);int a=r101_choose(&h,0,5,70000,50000)==R101_ACCEPT;r101_record(&h,a);n+=a;assert(h.assisted*20<=h.count*9);}
    assert(n>=19&&n<=21);
    for(unsigned i=0;i<48;i++){r101_expire(&h);r101_record(&h,0);}
    assert(h.assisted==0);
    r101_expire(&h);assert(r101_choose(&h,8,8,70000,50000)==R101_BACKLOG);
    assert(mvd_packet_limit(1,1,0)==393216&&mvd_packet_limit(1,1,1)==524288);
    assert(mvd_packet_limit(0,1,1)==393216);
    printf("r101 rolling schedule tests passed, recent targets=%u\n",n);
}
