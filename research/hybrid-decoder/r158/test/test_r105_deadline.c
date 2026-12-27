#include "../src/r105_deadline.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    r101_history h={.count=47,.assisted=10};
    r105_prediction p=r105_predict(0,3,70,50,16,20,80,0,0);
    assert(p.cpu==90&&p.mvd==233);
    assert(r105_choose(&h,R104_RELATIVE,0,0,p,4,0)==R101_ACCEPT);
    assert(r105_choose(&h,R104_RELATIVE,8,0,p,4,0)==R104_HARD);
    assert(r105_choose(&h,R101_ACCEPT,0,7,p,4,0)==R104_RELATIVE);
    h.assisted=21;assert(r105_choose(&h,R101_ACCEPT,0,0,p,4,0)==R101_CEILING);
    assert(r105_calibrate(0,80)==10);
    h.assisted=10;
    assert(r105_conservative(&h,R101_ACCEPT,3,0,(r105_prediction){300,80,40},4,0)==R101_ACCEPT);
    assert(r105_conservative(&h,R104_RELATIVE,0,0,p,4,0)==R101_ACCEPT);
    assert(r105_conservative(&h,R104_RELATIVE,4,0,p,4,0)==R104_RELATIVE);
    assert(r105_conservative(&h,R104_RELATIVE,0,0,p,4,1)==R104_RELATIVE);
    puts("r105 deadline guard tests passed");
}
