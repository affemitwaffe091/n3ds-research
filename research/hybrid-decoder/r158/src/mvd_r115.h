/* QA only. Peek-identified early snapshots with authoritative later verification. */
static int r115_on,r115_peek,r115_raw,r115_reorder,r115_single;
enum { R115_MAX=512, R115_PENDING=16 };
static u64 r115_epoch,r115_peek_ticks;
static unsigned r115_calls,r115_pend,r115_early_count,r115_verified,r115_bad,r115_fallback;
static struct r115_entry {
    u64 submit,decode,peek,pop,ipc,peek_ipc,early_pub;
    unsigned dec_count,pop_count,rc,words[18],pop_words[18],offset,valid,exact,hash;
    u8 *snapshot;
} r115_rows[R115_MAX];
static void r115_reset(void){
    if(!r115_on)return;
    for(unsigned i=0;i<R115_MAX;i++)free(r115_rows[i].snapshot);
    memset(r115_rows,0,sizeof r115_rows);
    r115_epoch=svcGetSystemTick();r115_calls=r115_pend=r115_early_count=r115_verified=r115_bad=r115_fallback=0;r115_peek_ticks=0;
}
static struct r115_entry *r115_row(unsigned serial){
    return r115_on&&serial<R115_MAX?&r115_rows[serial]:NULL;
}
static double r115_rel(u64 t){return t&&t>=r115_epoch?r51_ms(t-r115_epoch):-1.0;}
static void r115_after(r51_ctx *c,unsigned serial,u64 dt){
    struct r115_entry *a=r115_row(serial);if(!a)return;
    a->decode=svcGetSystemTick();a->dec_count=c->submitted;a->ipc=dt;
    if(!r115_peek)return;
    /* Poison caller-side response words; service may still return its own
     * uninitialized fields. A changed word is not proof of validity. */
    u32 *q=getThreadCommandBuffer();
    u32 poison=serial&1?0x5a5a5a5a:0xa5a5a5a5;
    for(unsigned j=0;j<18;j++)q[j]=poison;
    q[0]=0x000b0000;
    u64 t=svcGetSystemTick();Result rc=svcSendSyncRequest(c->h);
    a->peek=svcGetSystemTick();a->peek_ipc=a->peek-t;r115_peek_ticks+=a->peek_ipc;r115_calls++;
    a->rc=R_FAILED(rc)?(u32)rc:q[1];
    if(R_FAILED(rc))return;
    memcpy(a->words,q,sizeof a->words);
    if(a->rc!=R51_PIC||((q[0]>>6)&63)<17)return;
    const unsigned bytes=8160u*64;
    u32 base=osConvertVirtToPhys(c->work),bus=q[9];
    if(bus<base||c->worksize<R63_BYTES+bytes||bus-base>c->worksize-R63_BYTES-bytes||
       (bus&7)||q[2]!=1920||q[3]!=1088)return;
    a->offset=bus-base;a->valid=1;
    if(r115_peek>=3&&r90_stream&&r71_active&&r73_mode==2&&!r113_split){
        int slot=r93_slot_for_pts(serial);
        if(slot<0)return;
        u64 lock=svcGetSystemTick();LightLock_Lock(&r88_guard);u64 held=svcGetSystemTick();
        if(r116_mode)r116_cost[0]+=held-lock;
        if(r93_serial[slot]==serial+1&&!r71_disposable[slot]&&!r71_targets[slot]){
            /* No inference from content. Require the firmware's picture ID,
             * native progressive tiled layout and both address aliases. */
            if(q[10]==serial&&q[8]==r51_va(c->work+a->offset)&&
               !q[12]&&!q[13]&&!q[14]&&(q[17]&255)==1&&
               !!q[11]==!!r100_idr[slot]&&!r115_pending_serial[slot]&&
               !r69_packed[slot]&&!__atomic_load_n(&r71_captured[slot],__ATOMIC_ACQUIRE)&&
               (!r96_selective||r90_ref_live[slot]||r90_last_meta[slot])){
                if(r115_peek==5){
                    unsigned cursor=__atomic_load_n(&r90_cpu_cursor,__ATOMIC_ACQUIRE);
                    unsigned end=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE);
                    int urgent=0;
                    for(unsigned k=cursor;k<end&&k<cursor+8;k++){
                        unsigned j=r93_input_order[k%180];
                        if(r71_targets[j]&&r73_col[j]==(unsigned)slot){urgent=1;break;}
                    }
                    if(!urgent){r116_select_skip++;if(r116_mode)r116_cost[1]+=svcGetSystemTick()-held;LightLock_Unlock(&r88_guard);return;}
                }
                r115_pending_serial[slot]=serial+1;r115_pending_bus[slot]=bus;
                if(r71_capture(c->work,c->worksize,bus,slot,1)&&
                   __atomic_load_n(&r71_captured[slot],__ATOMIC_ACQUIRE)){
                    a->early_pub=svcGetSystemTick();r115_early_count++;
                    if(r116_mode){r116_pin_tick[slot]=a->early_pub;if(++r116_pins>r116_peak_pins)r116_peak_pins=r116_pins;}
                }else{r115_pending_serial[slot]=r115_pending_bus[slot]=0;r115_fallback++;}
            }else r115_fallback++;
        }
        if(r116_mode)r116_cost[1]+=svcGetSystemTick()-held;
        LightLock_Unlock(&r88_guard);return;
    }
    /* Separate content oracle from identity. Observe a bounded number
     * only, never publish this data to a worker. */
    if(r115_peek!=2||c->submitted>100||r115_pend>=R115_PENDING)return;
    u8 *src=c->work+a->offset+R63_BYTES;
    if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,bytes)))return;
    a->snapshot=malloc(bytes);if(!a->snapshot)return;
    memcpy(a->snapshot,src,bytes);r115_pend++;
    a->hash=av_crc(av_crc_get_table(AV_CRC_32_IEEE_LE),0,a->snapshot,bytes);
}
static void r115_pop_record(r51_ctx *c,unsigned serial){
    struct r115_entry *a=r115_row(serial);if(!a)return;
    a->pop=svcGetSystemTick();a->pop_count=c->submitted;
    memcpy(a->pop_words,c->q,sizeof a->pop_words);
    /* Compare snapshot from this very submission only to authority. */
    if(a->snapshot){
        unsigned bytes=8160u*64;u32 base=osConvertVirtToPhys(c->work);
        if(c->q[9]>=base&&c->q[9]-base==a->offset&&
           a->offset<=c->worksize-R63_BYTES-bytes){
            u8 *src=c->work+a->offset+R63_BYTES;
            if(R_SUCCEEDED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,bytes)))
                a->exact=memcmp(a->snapshot,src,bytes)==0?1:2;
        }else a->exact=3;
        free(a->snapshot);a->snapshot=NULL;r115_pend--;
    }
}
static int r115_capture_or_verify(r51_ctx *c,unsigned id,unsigned layout){
    unsigned serial=r90_stream?r93_serial[id]:0;
    if(!r90_stream||!r115_pending_serial[id])
        return r71_capture(c->work,c->worksize,c->q[9],id,layout);
    struct r115_entry *a=r115_row(serial-1);
    const unsigned bytes=8160u*64;u32 base=osConvertVirtToPhys(c->work),bus=c->q[9];
    int ok=r115_pending_serial[id]==serial&&r115_pending_bus[id]==bus&&
        c->q[10]==serial-1&&layout==1&&r69_packed[id]&&r121_validate(id)&&
        bus>=base&&c->worksize>=R63_BYTES+bytes&&bus-base<=c->worksize-R63_BYTES-bytes;
    int full=r115_peek==3;
    if(ok&&full){
        u8 *src=c->work+(bus-base)+R63_BYTES;u64 t=svcGetSystemTick();
        ok=R_SUCCEEDED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,bytes));
        if(r116_mode)r116_cost[6]+=svcGetSystemTick()-t;
        t=svcGetSystemTick();if(ok)ok=!memcmp(src,r69_packed[id],bytes);
        if(r116_mode)r116_cost[7]+=svcGetSystemTick()-t;
    }
    if(r116_mode&&r116_pin_tick[id]){r116_cost[9]+=svcGetSystemTick()-r116_pin_tick[id];r116_pin_tick[id]=0;r116_pins--;}
    if(a)a->exact=ok?(full?1:4):2;
    r115_pending_serial[id]=r115_pending_bus[id]=0;
    if(ok){r115_verified++;return 1;}
    r115_bad++;app_log("r115 EARLY verification failed serial=%u",serial);
    return 0; /* experiment must fail, not silently use suspect output */
}
static void r115_dump(unsigned run){
    char path[128];snprintf(path,sizeof path,DIR "/r115-life-%u.csv",run);
    FILE *f=fopen(path,"w");if(!f){app_log("r115 csv open failed run=%u",run);return;}
    fprintf(f,"serial,submit,ipc,decode,peek,peek_ipc,pop,dec_count,pop_count,rc,valid,offset,exact,hash,early_pub");
    for(unsigned j=0;j<18;j++)fprintf(f,",peek%u",j);
    for(unsigned j=0;j<18;j++)fprintf(f,",pop%u",j);
    fputc('\n',f);
    unsigned n=0,delayed=0,more=0,valid=0,same=0,exact=0,bad=0;u64 latency=0;
    for(unsigned i=0;i<R115_MAX;i++){
        struct r115_entry *a=&r115_rows[i];if(!a->submit)continue;
        if(a->pop&&a->decode){n++;unsigned d=a->pop_count-a->dec_count;delayed+=!!d;more+=d;latency+=a->pop-a->decode;}
        if(a->valid){valid++;same+=a->words[10]==i&&a->words[9]==a->pop_words[9];}
        exact+=a->exact==1;bad+=a->exact==2||a->exact==3;
        fprintf(f,"%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%u,%u,%08lx,%u,%u,%u,%08lx",
            i,r115_rel(a->submit),r51_ms(a->ipc),r115_rel(a->decode),r115_rel(a->peek),r51_ms(a->peek_ipc),r115_rel(a->pop),
            a->dec_count,a->pop_count,(unsigned long)a->rc,a->valid,a->offset,a->exact,(unsigned long)a->hash);
        fprintf(f,",%.3f",r115_rel(a->early_pub));
        for(unsigned j=0;j<18;j++)fprintf(f,",%08lx",(unsigned long)a->words[j]);
        for(unsigned j=0;j<18;j++)fprintf(f,",%08lx",(unsigned long)a->pop_words[j]);
        fputc('\n',f);
        free(a->snapshot);a->snapshot=NULL;
    }
    int err=ferror(f);if(fclose(f))err=1;
    app_log("r115 result run=%u saved=%d pictures=%u delayed=%u additional=%u decode_pop_ms=%.3f peek_calls=%u peek_ms=%.3f valid=%u same_id_addr=%u exact=%u mismatch=%u",
        run,!err,n,delayed,more,r51_ms(latency),r115_calls,r51_ms(r115_peek_ticks),valid,same,exact,bad);
    if(r115_peek>=3)app_log("r115 early run=%u published=%u verified=%u bad=%u fallback=%u",run,r115_early_count,r115_verified,r115_bad,r115_fallback);
}

static void r116_dump(unsigned run){
    char path[128];snprintf(path,sizeof path,DIR "/r116-work-%u.csv",run);
    FILE *f=fopen(path,"w");if(!f)return;
    fprintf(f,"serial,pts,poc,frame_num,bytes,hash,flags,choose,col,refs,tex_ms,ready_ms,draw_ms,consume_ms\n");
    for(unsigned i=0;i<r116_count;i++){
        struct r116_assignment *a=&r116_plan[i];
        fprintf(f,"%u,%.9f,%d,%d,%u,%08lx,%u,%u,%u,",a->serial,a->pts,a->poc,a->frame_num,a->bytes,a->hash,a->flags,a->choose,a->col);
        for(unsigned j=0;j<a->nrefs;j++)fprintf(f,"%s%u",j?":":"",a->refs[j]);
        fprintf(f,",%.3f,%.3f,%.3f,%.3f\n",r114_rel(r116_tex[i]),r114_rel(r116_ready[i]),r114_rel(r116_draw[i]),r114_rel(r116_consume[i]));
    }
    int err=ferror(f);if(fclose(f))err=1;
    app_log("r116 costs run=%u saved=%d lockwait=%.3f lockhold=%.3f cache=%.3f alloc=%.3f copy=%.3f signal=%.3f latecache=%.3f compare=%.3f poplock=%.3f pin_ms=%.3f",
        run,!err,r51_ms(r116_cost[0]),r51_ms(r116_cost[1]),r51_ms(r116_cost[2]),r51_ms(r116_cost[3]),r51_ms(r116_cost[4]),
        r51_ms(r116_cost[5]),r51_ms(r116_cost[6]),r51_ms(r116_cost[7]),r51_ms(r116_cost[8]),r51_ms(r116_cost[9]));
}

static void r118_dump(unsigned run){
    char path[128];snprintf(path,sizeof path,DIR "/r118-stage-%u.csv",run);
    FILE *f=fopen(path,"w");if(!f){app_log("r118 export failed run=%u",run);return;}
    fprintf(f,"serial,choose,cpu_begin_ms,cpu_end_ms,cpu_wait_ms,upload_begin_ms,upload_end_ms,upload_bytes,upload_vram,rect_bytes,scene_calls,scene_rects,scene_submit_ms,feed_begin_ms,feed_end_ms,ipc_first_ms,ipc_last_ms,ipc_ms,ipc_calls,rect_copy_ms,meta_expand_ms,meta_blocks,parse_sample_ms,parse_samples,geom_sample_ms,geom_samples\n");
    for(unsigned i=0;i<r116_count&&i<R114_LIMIT;i++){
        struct r118_row *a=&r118_rows[i];
        fprintf(f,"%u,%u,%.3f,%.3f,%.3f,%.3f,%.3f,%u,%u,%u,%u,%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%u,%.3f,%.3f,%u,%.3f,%u,%.3f,%u\n",
            i+1,r116_plan[i].choose,r114_rel(a->cpu_begin),r114_rel(a->cpu_end),r51_ms(a->cpu_wait),
            r114_rel(a->upload_begin),r114_rel(a->upload_end),a->upload_bytes,a->upload_vram,a->rect_bytes,
            a->scene_calls,a->scene_rects,r51_ms(a->scene_ticks),r114_rel(a->feed_begin),r114_rel(a->feed_end),
            r114_rel(a->ipc_first),r114_rel(a->ipc_last),r51_ms(a->ipc_ticks),a->ipc_calls,r51_ms(a->rect_copy_ticks),
            r51_ms(a->meta_expand_ticks),a->meta_blocks,r51_ms(a->parse_sample_ticks),a->parse_samples,
            r51_ms(a->geom_sample_ticks),a->geom_samples);
    }
    int err=ferror(f);if(fclose(f))err=1;
    app_log("r118 export run=%u saved=%d mode=%d",run,!err,r118_mode);
}

static void r118c_dump(unsigned run){
    char path[128];snprintf(path,sizeof path,DIR "/r118c-life-%u.csv",run);
    FILE *f=fopen(path,"w");if(!f){app_log("r118c export failed run=%u",run);return;}
    fprintf(f,"serial,slot,live,live_vram,ready,geometry,planned,uses,dpb,free_vram,free_linear,prefer_vram,reclaim_ms,dpb_dead_ms,uses_zero_ms\n");
    for(unsigned i=0;i<r116_count&&i<R114_LIMIT;i++){
        struct r118c_life *a=&r118c_rows[i];
        fprintf(f,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%.3f,%.3f,%.3f\n",
            i+1,a->slot,a->live,a->live_vram,a->ready,a->geometry,a->planned,a->uses,a->dpb,a->free_vram,a->free_linear,a->prefer_vram,
            r114_rel(a->reclaim),r114_rel(a->dpb_dead),r114_rel(a->uses_zero));
    }
    int err=ferror(f);if(fclose(f))err=1;
    app_log("r118c export run=%u saved=%d pool=%u policy=%u",run,!err,r118c_vram,r118c_policy);
}
