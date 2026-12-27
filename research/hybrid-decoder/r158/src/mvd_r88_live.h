/* Live backend. Uses the same checked MVD service, entropy hooks,
 * texture pool and geometry ring as r87; no fixture or QA screen. */
#include "../vp/hybrid88.h"
void hy88_cancel(void){
    __atomic_store_n(&r88_cancelled,1,__ATOMIC_RELEASE);
    if(__atomic_load_n(&r88_active,__ATOMIC_ACQUIRE)){
        __atomic_store_n(&r71_abort,1,__ATOMIC_RELEASE);
        LightEvent_Signal(&r71_event);LightEvent_Signal(&r83_signal);
    }
}
void hy88_clear_cancel(void){__atomic_store_n(&r88_cancelled,0,__ATOMIC_RELEASE);}
static int r88_cancel_now(void){return __atomic_load_n(&r88_cancelled,__ATOMIC_ACQUIRE);}
int hy88_setup(void){
    r99_cpu_us=75000;r99_mvd_us=48000;
    LightLock_Init(&r88_guard);
    const unsigned texbytes=1024u*256u*2u;
    unsigned vram_count=r118_active&&r118_mode==2?0:6;
    if(r118_active&&(r118_mode==3||r118_mode==6)){
        if(vramSpaceFree()>=9u*texbytes)vram_count=8;
        else {app_log("r118 eight-VRAM rejected headroom=%lu",vramSpaceFree());return 0;}
    }
    if(r118c_vram>=6&&r118c_vram<=8){
        if(vramSpaceFree()>=(r118c_vram+1)*texbytes)vram_count=r118c_vram;
        else {app_log("r118c requested pool rejected headroom=%lu",vramSpaceFree());if(r118_active)return 0;}
    }
    unsigned requested=r119_requested?r119_requested:(vp_r104_expand&&linearSpaceFree()>=32*1024*1024?32:16);
    r75_rects=malloc(R75_MAXRECT*sizeof *r75_rects);
    if(!r75_rects)return 0;
    if(!r131c_prepare_overflow()){free(r75_rects);r75_rects=NULL;return 0;}
    app_log("r131c overflow slots=%u bytes=%lu",R131C_OVERFLOW_SLOTS,(unsigned long)(R131C_OVERFLOW_SLOTS*R75_MAXRECT*sizeof(r75_rect)));
    memset(&r119_stats,0,sizeof r119_stats);
    for(unsigned cap=requested;;cap=cap>16?cap-8:0){
        if(!cap)return 0;
        r81_slots=cap;
        r81_queue=r119_requested?16:(cap==32?16:8);
        /* Reserve 40 MiB post-pool LINEAR for the later decoder/audio
         * allocations and runtime. No resizing while textures are live.
         * QA must not silently compare a different requested capacity. */
        size_t lin=linearSpaceFree(),heap=vp_r119_heap_free();
        if(r119_requested&&(lin<(size_t)(cap-vram_count)*texbytes+40u*1024*1024||
            heap<r81_queue*sizeof *r81_jobs+24u*1024*1024)){
            app_log("r119 fallback cap=%u reason=headroom linear=%lu heap=%lu",cap,(unsigned long)lin,(unsigned long)heap);
            if(r118_active)return 0;
            continue;
        }
        r81_jobs=malloc(r81_queue*sizeof *r81_jobs);
        if(!r81_jobs){
            if(!r119_requested||r118_active)return 0;
            app_log("r119 fallback cap=%u reason=geometry allocation",cap);continue;
        }
        for(unsigned i=0;i<cap;i++){
            int vram=i>=cap-vram_count;
            if(!(vram?C3D_TexInitVRAM(&r81_pool[i],1024,256,GPU_RGB565):
                       C3D_TexInit(&r81_pool[i],1024,256,GPU_RGB565)))break;
            r81_allocated++;
            C3D_TexSetFilter(&r81_pool[i],GPU_LINEAR,GPU_LINEAR);
            C3D_TexSetWrap(&r81_pool[i],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
        }
        if(r81_allocated==cap)break;
        while(r81_allocated)C3D_TexDelete(&r81_pool[--r81_allocated]);
        free(r81_jobs);r81_jobs=NULL;
        app_log("r119 fallback cap=%u reason=texture allocation",cap);
        if(!r119_requested||r118_active)return 0;
    }
    app_log("r104 resources requested=%d textures=%u geometry=%u",vp_r104_expand,r81_slots,r81_queue);
    app_log("r118 pool requested mode=%d vram_count=%u",r118_active?r118_mode:0,vram_count);
    if(r119_requested)app_log("r119 pool requested=%u actual=%u geometry=%u vram=%u heap=%lu linear=%lu",requested,r81_slots,r81_queue,vram_count,(unsigned long)vp_r119_heap_free(),linearSpaceFree());
    if(r133_probe==4||r140_long_active||r144_arm||r149_probe||r155_live_active)r138_capacity_note((r138_capacity){requested,r81_slots,r81_queue,vram_count});
    r84_vram=vram_count;
    hy88_clear_cancel();
    app_log("r88 live pool linear=%lu vram=%lu",linearSpaceFree(),vramSpaceFree());
    return 1;
}
unsigned hy88_capacity(void){return r81_slots;}
void hy88_cleanup(void){
    /* Caller has joined decoder and drained GPU. */
    memset(r75_has,0,sizeof r75_has);
    while(r81_allocated)C3D_TexDelete(&r81_pool[--r81_allocated]);
    free(r81_jobs);r81_jobs=NULL;
    free(r75_rects);r75_rects=NULL;
    r131c_free_overflow();
    r84_vram=0;r81_slots=16;r81_queue=8;
}
static int r88_play(r51_ctx *c,const r51_case *s,const r51_packet *pack){
    r83_position=r83_pending=r83_done=0;
    r88_published=r88_consumed=0;
    r83_mvd_wait=r83_upload_time=r83_mvd_end=0;r86_pad_time=0;
    LightEvent_Init(&r83_signal,RESET_ONESHOT);
    if(!r83_plan_order()||r88_cancel_now())return 0;
    LightLock_Lock(&r88_guard);
    __atomic_store_n(&r88_active,1,__ATOMIC_RELEASE);
    LightLock_Unlock(&r88_guard);
    if(r88_cancel_now())hy88_cancel();
    r83_args args={c,s,pack};
    /* Normal decoder thread is MVD producer; CPU worker stays on core2. */
    r83_producer(&args);
    while(!r83_abort()&&!r88_cancel_now()&&
          __atomic_load_n(&r88_consumed,__ATOMIC_ACQUIRE)<r88_count){
        LightEvent_WaitTimeout(&r83_signal,2000000);
    }
    int ok=!r83_abort()&&!r88_cancel_now()&&r83_done&&!r83_pending_now()&&
        __atomic_load_n(&r88_consumed,__ATOMIC_ACQUIRE)==r88_count;
    LightLock_Lock(&r88_guard);
    __atomic_store_n(&r88_active,0,__ATOMIC_RELEASE);
    LightLock_Unlock(&r88_guard);
    app_log("r88 group finish ok=%d n=%u target=%d shown_or_retired=%u uploads=%u",ok,r88_count,r71_count,r88_consumed,r81_uploads);
    return ok;
}
int hy88_run(const hy88_packet *pack,unsigned count,unsigned refs){
    if(r88_cancel_now()||!pack||count<12||count>180||!refs||refs>5)return 0;
    r51_packet p[180];
    r88_count=r73_n=count;r88_refs=refs;r73_refs=0;
    memset(r73_col,255,sizeof r73_col);memset(r75_refs_for,0,sizeof r75_refs_for);
    memset(r71_targets,0,sizeof r71_targets);
    int ok=1;
    for(unsigned i=0;i<count;i++){
        if(!pack[i].size||pack[i].size>R51_CAP||!r66_one_slice(pack[i].data,pack[i].size)){ok=0;break;}
        r63_data[i]=pack[i].data;r63_len[i]=pack[i].size;
        r71_disposable[i]=h264_disposable_access(pack[i].data,pack[i].size,0);
        r71_targets[i]=r71_disposable[i];r73_refs+=!r71_disposable[i];
        p[i]=(r51_packet){pack[i].data,pack[i].size,i==0?2:r71_disposable[i]?1:0};
        r88_pts[i]=pack[i].pts;
        unsigned j=i;
        while(j&&r88_pts[r88_order[j-1]]>pack[i].pts){r88_order[j]=r88_order[j-1];j--;}
        r88_order[j]=i;
    }
    if(ok)for(unsigned j=1;j<count;j++)if(r88_pts[r88_order[j]]<=r88_pts[r88_order[j-1]])ok=0;
    r71_count=count-r73_refs;r75_mode=1;
    if(ok&&r71_count)ok=r73_plan();else ok=0;
    r75_mode=0;
    unsigned targets=count/3;
    if(targets>(unsigned)r71_count)targets=r71_count;
    if(!targets)ok=0;
    if(ok&&!r88_cancel_now()){
        r73_choose(targets,1);
        ok=r81_reset(targets,0,0);
        if(ok){
            unsigned k=0;
            for(unsigned i=0;i<count;i++)if(r71_targets[i])r88_job[i]=k++;
            r88_live_wait=r83_active=r81_live=r71_active=r71_nohash=1;
            r71_verify=0;r73_mode=2;r86_pad=r87_pad=1;
            static const r51_case mode={"r88-player",1,800,224,1024,0,0};
            app_log("r88 group begin n=%u refs=%u assisted=%u pts=%.3f..%.3f",count,refs,targets,
                r88_pts[r88_order[0]],r88_pts[r88_order[count-1]]);
            ok=r51_run(&mode,p,NULL);
            r88_live_wait=r83_active=r81_live=r71_active=r71_nohash=r86_pad=r87_pad=0;
            for(unsigned i=0;i<count;i++){free(r69_packed[i]);r69_packed[i]=NULL;}
        }
    }else ok=0;
    r88_count=r73_n=r73_mode=r71_count=r75_mode=r78_mode=r74_flags=r80_bins=r80_timed=r81_defer=0;
    return ok;
}
#include "mvd_r90_stream.h"
static int r88_pump_locked(unsigned *id,double *pts){
    if(r88_cancel_now()||!__atomic_load_n(&r88_active,__ATOMIC_ACQUIRE))return 0;
    if(r83_abort())return -1;
    /* Before a retired texture is reused, synchronously fence the GPU.
     * r83_upload also fences the actual upload before returning the spare. */
    if(r83_pending_now()){
        C3Di_RenderQueueWaitDone();
        int rc=r83_upload();if(rc<0)return -1;
    }
    if(r88_published>=(r90_stream?r90_order_n:r88_count))return 0;
    unsigned i=r88_order[r90_stream?r88_published%180:r88_published];
    if(r90_stream&&r93_serial[i]>__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE))return 0;
    if(r71_targets[i]){
        unsigned j=r88_job[i];
        if(j>=__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE))return 0;
        if(r81_jobs[j%r81_queue].id!=i)return R120_RET("gpu",i,-1,-1);
        for(unsigned k=0;k<(r90_stream?180:i);k++)if(r75_refs_for[i][k]&&!r75_has[k])return 0;
    }else if(!r75_has[i])return 0;
    if(r90_stream&&r105_commit_ms[i]){
        unsigned k=r71_targets[i]?2:r71_disposable[i]?1:0;
        unsigned t=r71_targets[i]?__atomic_load_n(&r105_geom_ms[i],__ATOMIC_ACQUIRE):r105_tex_ms[i];
        if(r71_targets[i])for(unsigned j=0;j<180;j++)if(r75_refs_for[i][j]&&r105_tex_ms[j]>t)t=r105_tex_ms[j];
        if(t>=r105_commit_ms[i]){
            unsigned actual=t-r105_commit_ms[i];
            int error=(int)actual-(int)r105_pred_ms[i];
            r105_cal_count[k]++;r105_cal_abs[k]+=error<0?-error:error;r105_cal_signed[k]+=error;
            if(vp_r105_mode==2||vp_r105_mode==4)r105_bias[k]=r105_calibrate(r105_bias[k],error+r105_bias[k]);
            if(r105_deadline_valid[i]&&actual>r105_deadline_ms[i]){r105_late[k]++;r105_missed_ms[k]+=actual-r105_deadline_ms[i];}
        }
    }
    if(r116_mode&&r90_stream&&r93_serial[i]&&r93_serial[i]<=512)r116_ready[r93_serial[i]-1]=svcGetSystemTick();
    r156_row *tr=r156_at(r90_stream?r93_serial[i]:0);if(tr)tr->ready_at=r156_stamp();
    *id=i;*pts=r88_pts[i];r88_published++;
    if(r90_stream&&r100_idr[i]){
        r100_boundary_ready++;
        if(r100_boundary_pending&&r93_serial[i]==r100_boundary_seq+1){
            app_log("r100 IDR ready serial=%u delay_ms=%.3f queue=%u media=%.3f",r100_boundary_seq,
                r51_ms(svcGetSystemTick()-r100_boundary_start),r88_published-r83_position,r88_pts[i]);
            r100_boundary_pending=0;
        }
    }
    if(r90_stream&&!r90_first_ready){
        r90_first_ready=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE);
        app_log("r90 first ready after %u input AUs (group still open=%u)",r90_first_ready,!__atomic_load_n(&r90_eof,__ATOMIC_ACQUIRE));
    }
    return 1;
}
static int r88_consume_locked(unsigned id){
    if(!__atomic_load_n(&r88_active,__ATOMIC_ACQUIRE)||r83_position>=(r90_stream?r90_order_n:r88_count)||
       r88_order[r90_stream?r83_position%180:r83_position]!=id)return R120_RET("present",id,-1,0);
    int kind=r71_targets[id]?2:1;
    if(kind==2){
        if(r88_job[id]!=r81_drawn)return R120_RET("present",id,-1,0);
        r81_drawn++;
        __atomic_store_n(&r81_head,r81_drawn,__ATOMIC_RELEASE);
    }
    if(r90_stream){
        if(r90_retired[id])return R120_RET("present",id,-1,0);
        r90_retired[id]=1;
        if(kind==2)for(unsigned j=0;j<180;j++)if(r75_refs_for[id][j]){
            if(!r90_uses[j])return R120_RET("present",id,-1,0);
            if(r119_requested&&r75_has[j])r119_stats.refs[r119_residency[j]]++;
            if(!--r90_uses[j]){struct r118c_life *a=r118c_row(j);if(a)a->uses_zero=svcGetSystemTick();}
        }
    }
    if(r116_mode&&r90_stream&&r93_serial[id]&&r93_serial[id]<=512)r116_consume[r93_serial[id]-1]=svcGetSystemTick();
    r156_row *tr=r156_at(r90_stream?r93_serial[id]:0);if(tr)tr->consume_at=r156_stamp();
    r83_position++;
    __atomic_store_n(&r88_consumed,r83_position,__ATOMIC_RELEASE);
    LightEvent_Signal(&r83_signal);
    return kind;
}
/* Draw into the existing player scene. Coordinates match normal
 * 1920x1080 crop, not the padded 1088-line coded raster. */
/* Intermediate batches render into the same framebuffer but are not
 * transferred to LCD. The linked C3D_FrameEnd checks target->used.
 * FrameEnd resets C2D indices; blocking FrameBegin waits for the GPU
 * before reusing vertices and indices. The framebuffer is not cleared. */
static int r131c_restart_batch(C3D_RenderTarget *target){
    C2D_Flush();
    target->used=false;
    C3D_FrameEnd(0);
    if(!C3D_FrameBegin(0))return 0;
    if(!C3D_FrameDrawOn(target))return 0;
    C2D_SceneTarget(target);
    r131c_batches++;
    return 1;
}
static int r88_scene_locked(unsigned id,float x,float y,float w,float h,C3D_RenderTarget *target){
    if(!__atomic_load_n(&r88_active,__ATOMIC_ACQUIRE)||id>=r88_count)return R120_RET("gpu",id,-1,0);
    r75_rect one={.k={.a=id,.b=id,.w=64},.w=480,.h=272};
    r75_rect *rect=&one;unsigned n=1;
    if(r71_targets[id]){
        r81_job *j=&r81_jobs[r88_job[id]%r81_queue];
        if(j->id!=id)return R120_RET("gpu",id,-1,0);
        rect=r131c_job_rect(j);n=j->n;
    }
    if(r116_mode&&r90_stream&&r93_serial[id]&&r93_serial[id]<=512&&!r116_draw[r93_serial[id]-1])r116_draw[r93_serial[id]-1]=svcGetSystemTick();
    /* Mode 1 deliberately omits video draws only. Diagnostic, not playback. */
    struct r118_row *r118=r118_row(r90_stream?r93_serial[id]:0);
    u64 r118_start=r118?svcGetSystemTick():0;
    if(r118){r118->scene_calls++;r118->scene_rects+=n;}
    r156_row *tr=r156_at(r90_stream?r93_serial[id]:0);
    uint32_t tr_start=tr?r156_stamp():0;
    if(tr){if(!tr->scene_first)tr->scene_first=tr_start;tr->scene_calls++;}
    if(r118_active&&r118_mode==1)return 1;
    if(!rect||!n||n>R75_MAXRECT)return R120_RET("gpu",id,-1,0);
    /* Validate every chunk before rendering, even if the second pass will
     * need a separate frame. Never blend a partial or invalid geometry. */
    unsigned chunked=n>R80_LIMIT;
    if(chunked){
        for(unsigned i=0;i<n;i++){
            const r75_rect *r=&rect[i];const r75_key *k=&r->k;
            if(!r->w||!r->h||r->x+r->w>480||r->y+r->h>272||
               k->a>=180||k->b>=180||k->w>64||!r75_has[k->a]||!r75_has[k->b])
                return R120_RET("gpu-overflow",id,-1,0);
        }
    }else if(!r80_group(&r80_order,rect,n,r75_has))return R120_RET("gpu",id,-1,0);
    unsigned used=0,splits=r131c_batches;
    for(unsigned l=0;l<2;l++){
      for(unsigned base=0;base<n;base+=R80_LIMIT){
        unsigned count=n-base<R80_LIMIT?n-base:R80_LIMIT;
        if(chunked&&!r80_group(&r80_order,rect+base,count,r75_has))return R120_RET("gpu-overflow",id,-1,0);
        for(unsigned i=0;i<r80_order.count[l];i++){
            const r75_rect *r=&rect[base+r80_order.order[l][i]];
            unsigned ref=l?r->k.b:r->k.a;
            float a=r->x,b=r->x+r->w,c=r->y,d=r->y+r->h;
            if(c>=270)continue;
            if(d>270)d=270;
            float u0=a*800.0f/480.0f,u1=b*800.0f/480.0f;
            float v0=c*224.0f/272.0f,v1=d*224.0f/272.0f;
            float dx=r->k.dx[l]*(800.0f/7680.0f),dy=r->k.dy[l]*(224.0f/4352.0f);
            float aa=r->k.dx[l]?r75_limit(u0+dx,800):u0,bb=r->k.dx[l]?r75_limit(u1+dx,800):u1;
            float cc=r->k.dy[l]?r75_limit(v0+dy,224):v0,dd=r->k.dy[l]?r75_limit(v1+dy,224):v1;
            Tex3DS_SubTexture sub={1,1,aa/1024,1-cc/256,bb/1024,1-dd/256};
            C2D_Image img={&r75_tex[ref],&sub};C2D_ImageTint tint;
            if(l)C2D_AlphaImageTint(&tint,(64-r->k.w)/64.0f);
            if(used==R131C_VIDEO_OBJECTS){
                if(!r131c_restart_batch(target))return R120_RET("gpu-batch",id,-1,0);
                used=0;
            }
            if(!C2D_DrawImageAt(img,x+a*w/480,y+c*h/270,0.5f+l*0.01f,l?&tint:NULL,(b-a)*w/480,(d-c)*h/270))return R120_RET("gpu",id,-1,0);
            used++;
        }
      }
      C2D_Flush();
    }
    if(r131c_batches!=splits){
        r131c_batch_pictures++;
        app_log("r131c rendered batches serial=%u rect=%u splits=%u",r90_stream?r93_serial[id]:0,n,r131c_batches-splits);
    }
    if(r118)r118->scene_ticks+=svcGetSystemTick()-r118_start;
    if(tr){tr->scene_last=r156_stamp();tr->scene_ticks+=tr->scene_last-tr_start;}
    return 1;
}

static unsigned r104_ready_kind(unsigned i){
    if(r93_serial[i]>__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE))return 1;
    if(!r71_targets[i])return r75_has[i]?0:2;
    unsigned j=r88_job[i];
    if(j>=__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE))return 3;
    for(unsigned k=0;k<180;k++)if(r75_refs_for[i][k]&&!r75_has[k])return 4;
    return 0;
}
static void r104_sample_order(void){
    if(!r90_stream||!__atomic_load_n(&r88_active,__ATOMIC_ACQUIRE))return;
    u64 now=svcGetSystemTick(),dt=now-r104_block_last;
    if(r104_block_last&&dt<SYSCLOCK_ARM11/10)return;
    if(r104_block_last&&dt<SYSCLOCK_ARM11)r104_block_ticks[r104_block_kind]+=dt;
    r104_block_last=now;
    unsigned kind=0,behind=0,blocked=0,ready=r88_published-r83_position;
    for(unsigned j=r88_published;j<r90_order_n;j++){
        unsigned k=r104_ready_kind(r88_order[j%180]);
        if(k&&!blocked){kind=k;blocked=1;}
        else if(!k){if(blocked)behind++;else ready++;}
    }
    r104_block_kind=kind;r104_blocked[kind]++;
    if(behind>r104_peak_behind)r104_peak_behind=behind;
    if(ready>r104_peak_ready)r104_peak_ready=ready;
}
/* 0 unknown/no order, 1 assignment, 2 MVD, 3 CPU, 4 texture ref,
 * 5 metadata on CPU coded path, 6 texture pool, 7 geometry backpressure. */
static unsigned r105_block_reason(unsigned i){
    unsigned k=r104_ready_kind(i);
    if(k==2&&r105_texture_full&&r83_pending_now())return 6;
    if(k==3){
        unsigned active=__atomic_load_n(&r105_cpu_serial,__ATOMIC_ACQUIRE);
        if(active&&active<=r93_serial[i]){
            if(__atomic_load_n(&r104_cpu_waiting,__ATOMIC_ACQUIRE))return 5;
            if(__atomic_load_n(&r104_geometry_waiting,__ATOMIC_ACQUIRE))return 7;
        }
    }
    return k;
}
void hy105_trace(int drawing,unsigned ring,int due,int hold,double clock){
    if(!__atomic_load_n(&r88_active,__ATOMIC_ACQUIRE))return;
    LightLock_Lock(&r88_guard);
    if(!r90_stream||!__atomic_load_n(&r88_active,__ATOMIC_ACQUIRE)){LightLock_Unlock(&r88_guard);return;}
    unsigned now=(unsigned)osGetTime(),elapsed=now-r105_last_trace;
    r105_clock_valid=drawing;r105_clock=clock;
    if(r105_empty&&drawing&&elapsed<100)r105_critical[r105_last_kind]+=elapsed;
    r105_last_trace=now;
    if(!drawing){
        r105_low=r105_empty=r105_held=0;r105_last_kind=0;
        LightLock_Unlock(&r88_guard);return;
    }
    unsigned events=0;
    if(ring<4&&!r105_low){r105_low=1;events|=1;r105_trace_count[0]++;}
    if(ring>=6)r105_low=0;
    if(!ring&&due&&!r105_empty){r105_empty=1;r105_empty_start=now;events|=2;r105_trace_count[1]++;}
    if(hold&&!r105_held){events|=4;r105_trace_count[2]++;}
    if(r105_empty&&ring){r105_empty=0;events|=8;r105_trace_count[3]++;}
    if(!hold&&r105_held)events|=16;
    r105_held=hold;
    unsigned i=180,kind=0,behind=0;
    if((events||r105_empty)&&r88_published<r90_order_n){
        i=r88_order[r88_published%180];kind=r105_block_reason(i);
        if(events)for(unsigned j=r88_published+1;j<r90_order_n;j++)if(!r104_ready_kind(r88_order[j%180]))behind++;
    }
    if(behind>r105_ready_behind)r105_ready_behind=behind;
    r105_last_kind=kind;
    unsigned serial=i<180?r93_serial[i]:0,age=i<180&&r105_commit_ms[i]?now-r105_commit_ms[i]:0;
    unsigned prediction=i<180?r105_pred_ms[i]:0,deadline=i<180?r105_deadline_ms[i]:0;
    unsigned meta=__atomic_load_n(&r104_cpu_waiting,__ATOMIC_ACQUIRE)?__atomic_load_n(&r105_meta_slot,__ATOMIC_ACQUIRE):180;
    unsigned meta_serial=meta<180?r93_serial[meta]:0;
    if(events&2){
        r105_empty_serial=serial;r105_empty_kind=kind;r105_empty_prediction=prediction;
        r105_empty_age=age;r105_empty_behind=behind;r105_empty_meta=meta_serial;r105_empty_media=clock;
    }
    unsigned duration=r105_empty_start?now-r105_empty_start:0;
    unsigned onset_serial=r105_empty_serial,onset_kind=r105_empty_kind,onset_prediction=r105_empty_prediction;
    unsigned onset_age=r105_empty_age,onset_behind=r105_empty_behind,onset_meta=r105_empty_meta;
    double onset_media=r105_empty_media;
    unsigned committed=r90_plan_count,discovered=r104_discovered,cs=__atomic_load_n(&r105_cpu_serial,__ATOMIC_ACQUIRE);
    LightLock_Unlock(&r88_guard);
    if(events&1)app_log("r105 low media=%.3f ring=%u kind=%u serial=%u age=%u predicted=%u deadline=%u behind=%u meta_ref=%u committed=%u discovered=%u",
        clock,ring,kind,serial,age,prediction,deadline,behind,meta_serial,committed,discovered);
    if((events&4)||((events&8)&&duration>=25)||(events&16))
        app_log("r105 event mask=%u media=%.3f ring=%u kind=%u serial=%u age=%u predicted=%u deadline=%u empty_ms=%u behind=%u meta_ref=%u cpu_serial=%u onset_media=%.3f onset_serial=%u onset_kind=%u onset_age=%u onset_pred=%u onset_behind=%u onset_meta=%u",
            events,clock,ring,kind,serial,age,prediction,deadline,duration,behind,meta_serial,cs,onset_media,onset_serial,onset_kind,onset_age,onset_prediction,onset_behind,onset_meta);
}
int hy88_pump(unsigned *id,double *pts){
    LightLock_Lock(&r88_guard);int rc=r88_pump_locked(id,pts);r104_sample_order();LightLock_Unlock(&r88_guard);return rc;
}
int hy88_consume(unsigned id){
    LightLock_Lock(&r88_guard);int rc=r88_consume_locked(id);LightLock_Unlock(&r88_guard);return rc;
}
int hy88_scene(unsigned id,float x,float y,float w,float h,C3D_RenderTarget *target){
    LightLock_Lock(&r88_guard);int rc=r88_scene_locked(id,x,y,w,h,target);LightLock_Unlock(&r88_guard);return rc;
}

void hy119_report(double media,int paused,unsigned ready){
    if(!r119_requested)return;
    LightLock_Lock(&r88_guard);
    unsigned live[2]={0,0},geometry=0,blocked=180,missing=0,pinned=0,reclaimable=0,pending=0,pid=180,ps=0,bs=0,pending_needed=0;
    if(__atomic_load_n(&r88_active,__ATOMIC_ACQUIRE)){
        for(unsigned i=0;i<r81_slots;i++)if(r81_owner[i]<180)live[i>=r81_slots-r84_vram]++;
        geometry=__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE)-r81_drawn;
        pending=r83_pending;pid=r83_id;ps=pid<180?r93_serial[pid]:0;
        if(r88_published<r90_order_n){
            blocked=r88_order[r88_published%180];bs=r93_serial[blocked];
            if(r71_targets[blocked]){
                for(unsigned j=0;j<180;j++)if(r75_refs_for[blocked][j]&&!r75_has[j]){
                    missing++;if(pending&&j==pid)pending_needed=1;
                }
            }else if(!r75_has[blocked]){missing=1;pending_needed=pending&&blocked==pid;}
        }
        for(unsigned j=0;j<r81_slots;j++){
            unsigned i=r81_owner[j];if(i>=180)continue;
            pinned+=!!(r90_uses[i]||r90_ref_live[i]);
            reclaimable+=!!(r90_retired[i]&&!r90_uses[i]&&!r90_ref_live[i]);
        }
    }
    unsigned u0=r119_stats.uploads[0],u1=r119_stats.uploads[1],f0=r119_stats.refs[0],f1=r119_stats.refs[1],peak=r119_stats.peak,full=r119_stats.full;
    u64 t0=r119_stats.ticks[0],t1=r119_stats.ticks[1];
    LightLock_Unlock(&r88_guard);
    app_log("r119 sample media=%.3f paused=%d ready=%u cap=%u geometry=%u live_linear=%u live_vram=%u upload_linear=%u upload_vram=%u ref_linear=%u ref_vram=%u transfer_linear_ms=%.3f transfer_vram_ms=%.3f peak=%u pool_full=%u",
        media,paused,ready,r81_slots,geometry,live[0],live[1],u0,u1,f0,f1,r51_ms(t0),r51_ms(t1),peak,full);
    if(r140_long_active)r140_occupancy_note(r81_slots,live[0]+live[1]);
    if(pending||missing||live[0]+live[1]>=r81_slots-2)app_log("r120 pressure media=%.3f paused=%d ready=%u occupied=%u pinned=%u reclaimable=%u pending=%u pending_id=%u pending_serial=%u blocked_id=%u blocked_serial=%u missing_refs=%u pending_needed=%u",
        media,paused,ready,live[0]+live[1],pinned,reclaimable,pending,pid,ps,blocked,bs,missing,pending_needed);
}
