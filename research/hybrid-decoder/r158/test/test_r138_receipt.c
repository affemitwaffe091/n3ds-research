#include "r138_receipt.h"
#include <assert.h>
#include <stdio.h>
int main(int argc,char **argv){
    r138_receipt r;
    r138_reset(&r,0);
    r.complete=r.planned_count=r.planned_ok=r.capacity_count=r.pool_count=r.player_count=1;
    r.planned_shown=960;r.planned_ms=32021;
    r.capacity=(r138_capacity){48,48,16,8};
    r.pool=(r138_pool){28,0,5,402,402,397,0,0,5};
    r.player=(r138_player){.shown=960,.emitted=980,.dsp_frames=1533,.mvd_shown=607,.pred_shown=353};
    assert(r138_valid(&r));
    r.mode=2;
    r138_record(&r,(r138_hold){100,500,1,0});
    r138_record(&r,(r138_hold){300,500,0,200});
    r138_record(&r,(r138_hold){450,600,1,0});
    r138_record(&r,(r138_hold){500,600,2,50});
    r.player.holds=2;r.player.hold_ms=250;
    assert(r138_valid(&r));
    if(argc==2&&!strcmp(argv[1],"--emit")){
        if(fwrite(&r,168,1,stdout)!=1||fwrite(r.events,sizeof(r138_hold),r.n,stdout)!=r.n)return 1;
        return 0;
    }
    r.events[3].kind=0;assert(r138_valid(&r));
    r.events[3].duration_ms=49;assert(!r138_valid(&r));r.events[3].duration_ms=50;
    r.events[1].kind=1;assert(!r138_valid(&r));r.events[1].kind=0;
    r.events[3].kind=1;assert(!r138_valid(&r));r.events[3].kind=2;
    r.player.hold_ms=249;assert(!r138_valid(&r));r.player.hold_ms=250;
    r.player.holds=1;assert(!r138_valid(&r));r.player.holds=2;
    r.pool.release--;assert(!r138_valid(&r));r.pool.release++;
    r.capacity.vram=7;assert(!r138_valid(&r));r.capacity.vram=8;
    r.player.decoder_skips=1;assert(!r138_valid(&r));r.player.decoder_skips=0;
    r.player.audio_errors=1;assert(!r138_valid(&r));r.player.audio_errors=0;
    r.player_count=2;assert(!r138_valid(&r));r.player_count=1;
    assert(r138_valid(&r));
    r138_receipt long_arm=r;
    long_arm.planned_ms=95988;long_arm.planned_shown=2880;
    long_arm.player.shown=2880;long_arm.player.emitted=2900;
    long_arm.player.mvd_shown=1700;long_arm.player.pred_shown=1180;
    assert(r138_valid_for(&long_arm,2880,95900,96500)&&!r138_valid(&long_arm));
    long_arm.player.skipped=1;assert(!r138_valid_for(&long_arm,2880,95900,96500));long_arm.player.skipped=0;
    long_arm.planned_ms=95899;assert(!r138_valid_for(&long_arm,2880,95900,96500));
    r.n=R138_MAX_HOLDS;r138_record(&r,(r138_hold){0});assert(r.lost==1&&!r138_valid(&r));
    puts("r138 QA receipt: exact capacities/cleanup/render/audio, zero holds and 2 hold pairs, all guarded corruptions rejected");
}
