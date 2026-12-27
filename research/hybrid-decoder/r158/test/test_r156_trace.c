#include "r156_trace.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
    unsigned n=0;
    for(unsigned s=0;s<=24001;s++){int i=r156_index(s);if(i>=0){assert((unsigned)i==n);n++;}}
    assert(n==R156_ROWS&&r156_index(0)==-1&&r156_index(24001)==-1);
    assert(r156_index(900)==899&&r156_index(901)==-1&&r156_index(10350)==900);
    if(argc==2&&!strcmp(argv[1],"--emit")){
        r156_header h={.magic=R156_MAGIC,.version=1,.row_bytes=sizeof(r156_row),.rows=R156_ROWS,
            .epochs=1,.tick_hz=268111856,.tick_div=256,.windows=R156_WINDOWS};
        memcpy(h.window,r156_windows,sizeof h.window);
        r156_row *r=calloc(R156_ROWS,sizeof *r);assert(r);
        r[0]=(r156_row){.serial=1,.pts_ms=0,.bytes=120000,.flags=R156_HEADER|R156_COMMIT|R156_CLOCK|R156_IDR,
            .slice_type=1,.exact_supported=1,.commit=100,.deadline_ms=100,.mvd_begin=200,.mvd_decode=51000,
            .mvd_ipc=50000,.mvd_pop=52000,.mvd_capture_end=53000,.mvd_feed_end=54000,.upload_begin=55000,
            .upload_end=57000,.ready_at=58000,.consume_at=100000,.cpu_begin=200,.cpu_end=40000,.cpu_ok=1};
        r[1]=(r156_row){.serial=2,.pts_ms=33,.bytes=4000,.flags=R156_HEADER|R156_COMMIT|R156_DISPOSABLE|R156_CANDIDATE|R156_ELIGIBLE|R156_CPU|R156_CLOCK,
            .ref_count=1,.refs={1},.slice_type=3,.spatial=1,.exact_supported=1,.col_supported=1,.list0=1,.list1=1,.col_serial=1,
            .commit=200,.deadline_ms=130,.cpu_begin=40000,.cpu_end=100000,.cpu_wait=1000,.cpu_pub=102000,.cpu_ok=1,.ready_at=104000,.consume_at=140000};
        assert(fwrite(&h,sizeof h,1,stdout)==1);
        assert(fwrite(r,sizeof *r,R156_ROWS,stdout)==R156_ROWS);free(r);return 0;
    }
    puts("r156 mapping and wire layout pass");
}
