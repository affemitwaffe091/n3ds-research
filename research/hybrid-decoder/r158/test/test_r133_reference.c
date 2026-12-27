#include <stdio.h>
#include <limits.h>
#include "r133_packed.h"
int main(void){
    for(int f=-512;f<=512;f++){
        int got=r133_ref_is_frame((unsigned)f),expected=f==3||f==7;
        if(got!=expected){fprintf(stderr,"unexpected frame admission flags=%d\n",f);return 1;}
    }
    if(r133_ref_is_frame(UINT_MAX)||r133_ref_is_frame(0x80000003u))return 1;
    puts("compact reference flags: 3 and 7 only; 1023 tested other values and two high-bit refusals");
    return 0;
}
