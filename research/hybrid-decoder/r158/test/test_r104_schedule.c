#include "../src/r104_schedule.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    r101_history h={.count=47,.assisted=10};
    assert(r104_choose(&h,8,8,65000,50000,8,0,8,0,0,0)==R104_HARD);
    assert(r104_choose(&h,5,0,65000,50000,8,0,8,0,0,0)==R104_RELATIVE);
    assert(r104_choose(&h,5,0,65000,50000,12,5,8,0,1,1)==R101_ACCEPT);
    assert(r104_choose(&h,5,0,65000,50000,12,5,2,-3,0,1)==R104_RELATIVE);
    h.assisted=21;assert(r104_choose(&h,0,0,65000,50000,12,20,8,0,0,1)==R101_CEILING);
    puts("r104 schedule guard tests passed");
}
