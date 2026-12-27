#include "r155_live.h"
#include <assert.h>
#include <stdio.h>
#include <stddef.h>

int main(int argc,char **argv){
    r155_live_meta m={.magic=R155_MAGIC,.version=R155_VERSION,.header_bytes=sizeof m,
        .mode_flags=15,.attempts=1,.natural_eof=1,.finalized=1,.duration_ms=1297000,.last_ms=1296967,
        .width=1920,.height=1080,.fps_num=30,.fps_den=1,.source_frames=38910,
        .hybrid=1,.reader_eof=1,.decoder_done=1,.audio_done=1,.audio_rate=48000,.aac=1,.network_media=1,
        .heap_min_kib=20500,.heap_samples=648,.av_samples=120000,.av_min_ms=-25,.av_max_ms=45};
    r138_receipt r;
    r138_reset(&r,2);r.complete=r.capacity_count=r.pool_count=r.player_count=1;
    r.capacity=(r138_capacity){48,48,16,8};
    r.pool=(r138_pool){28,0,20,20000,20000,19990,0,0,10};
    r.player=(r138_player){.shown=38910,.emitted=38910,.dsp_frames=60796,.mvd_shown=20000,.pred_shown=18910};
    assert(r155_zero(&m,&r));
    if(argc==2&&!strcmp(argv[1],"--emit")){
        assert(fwrite(&m,sizeof m,1,stdout)==1);
        assert(fwrite(&r,offsetof(r138_receipt,events),1,stdout)==1);
        return 0;
    }
#define META_BAD(key,val) do { __typeof__(m.key) old=m.key;m.key=(val);assert(!r155_zero(&m,&r));m.key=old; }while(0)
#define PLAYER_BAD(key,val) do { __typeof__(r.player.key) old=r.player.key;r.player.key=(val);assert(!r155_zero(&m,&r));r.player.key=old; }while(0)
    META_BAD(attempts,2);META_BAD(natural_eof,0);META_BAD(finalized,0);META_BAD(return_code,-1);
    META_BAD(mode_flags,31);META_BAD(start_ms,1);META_BAD(last_ms,1290000);META_BAD(width,1280);
    META_BAD(fps_num,30000);META_BAD(reader_eof,0);META_BAD(decoder_done,0);META_BAD(audio_done,0);
    META_BAD(reader_error,-5);META_BAD(render_fail,1);META_BAD(fatal,1);META_BAD(audio_rate,0);
    META_BAD(network_media,0);META_BAD(pauses,1);META_BAD(seeks,1);META_BAD(lid_closes,1);META_BAD(rebuffer_events,1);
    META_BAD(heap_samples,0);META_BAD(av_samples,0);META_BAD(av_min_ms,90);META_BAD(source_frames,38911);
    PLAYER_BAD(emitted,38911);PLAYER_BAD(skipped,1);PLAYER_BAD(decoder_skips,1);
    PLAYER_BAD(intentional,1);PLAYER_BAD(reset_drops,1);PLAYER_BAD(resets,1);
    PLAYER_BAD(audio_errors,1);PLAYER_BAD(dsp_fallbacks,1);PLAYER_BAD(mvd_dropped,1);PLAYER_BAD(pred_dropped,1);
    r.pool.exhaust=1;assert(!r155_zero(&m,&r));r.pool.exhaust=0;
    r.pool.release--;assert(!r155_zero(&m,&r));r.pool.release++;
    r.capacity.vram=7;assert(!r155_zero(&m,&r));r.capacity.vram=8;
    m.source_frames=0;assert(r155_zero(&m,&r));m.source_frames=38910;
    r138_record(&r,(r138_hold){100,500,1,0});r138_record(&r,(r138_hold){180,500,0,80});
    r.player.holds=1;r.player.hold_ms=80;
    assert(r155_accounted(&m,&r)&&r155_full(&m,&r)&&!r155_zero(&m,&r));
    r.events[1].duration_ms=81;assert(!r155_accounted(&m,&r));r.events[1].duration_ms=80;
    r.lost=1;assert(!r155_accounted(&m,&r));r.lost=0;
    r.n=1;assert(!r155_accounted(&m,&r));r.n=2;
    r.planned_count=1;assert(!r155_accounted(&m,&r));r.planned_count=0;
    m.rebuffer_events=1;assert(r155_full(&m,&r)&&!r155_zero(&m,&r));m.rebuffer_events=0;
    puts("r155 receipt: natural EOF, exact frame accounting, no planned stop, holds and 40 negative guards pass");
}
