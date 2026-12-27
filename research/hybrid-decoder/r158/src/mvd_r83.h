/* One-shot timestamped hybrid QA. The MVD worker owns the service and its
 * output mapping while running. The app thread alone calls Citro2D/3D. */
#include "r83_order.h"

#include "../vp/hybrid88.h"
static unsigned r83_lead,r83_pending,r83_done,r83_position,r83_id;
static unsigned r88_count,r88_refs,r88_active,r88_published,r88_consumed;
static LightLock r88_guard;
static unsigned r88_order[180],r88_job[180];
static int r88_play(r51_ctx*,const r51_case*,const r51_packet*);
static int r90_play(r51_ctx*,const r51_case*);
static unsigned r88_total(void){return r88_count?r88_count:180;}
static unsigned r88_order_at(unsigned p){return r88_count?r88_order[p]:r83_order[p];}
static u8 *r83_src;
static unsigned r83_last[180],r83_rank[180];
static s32 r83_lag[180],r83_ready[180];
static u64 r83_mvd_end,r83_mvd_wait,r83_upload_time,r83_end;
static unsigned r84_vram_uploads;
static struct {
    unsigned state,line,id,serial,abort,cancel,pending,pending_id,head,tail,drawn,consumed,published,planned,discovered,cpu,meta,capacity,geometry,spare,selected;
    int code;
    const char *worker,*file,*func;
    u64 tick;
    unsigned q[40],owner[R104_SLOTS],slot_serial[180],pins[180],retired[180],dpb[180],has[180],target[180],captured[180],refs[180];
} r120_failure;
#include "r125_alloc.h"
#define R120_READ(x) __atomic_load_n(&(x),__ATOMIC_RELAXED)
static void r120_reset(void){memset(&r120_failure,0,sizeof r120_failure);memset(&r125_alloc,0,sizeof r125_alloc);}
void hy120_fault(const char *worker,const char *file,const char *func,unsigned line,unsigned id,int code,const u32 *words,unsigned spare,unsigned selected){
    if(!R120_READ(r90_stream)||R120_READ(r88_cancelled)||R120_READ(r71_abort))return;
    unsigned expected=0;
    if(!__atomic_compare_exchange_n(&r120_failure.state,&expected,1,0,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED))return;
    r120_failure.tick=svcGetSystemTick();
    r120_failure.worker=worker;r120_failure.file=file;r120_failure.func=func;r120_failure.line=line;r120_failure.code=code;
    r120_failure.id=id;r120_failure.serial=id<180?R120_READ(r93_serial[id]):0;
    r120_failure.abort=R120_READ(r71_abort);r120_failure.cancel=R120_READ(r88_cancelled);
    r120_failure.pending=R120_READ(r83_pending);r120_failure.pending_id=R120_READ(r83_id);
    r120_failure.head=R120_READ(r81_head);r120_failure.tail=R120_READ(r81_tail);r120_failure.drawn=R120_READ(r81_drawn);
    r120_failure.consumed=R120_READ(r88_consumed);r120_failure.published=R120_READ(r88_published);
    r120_failure.planned=R120_READ(r90_plan_count);r120_failure.discovered=R120_READ(r104_discovered);
    r120_failure.cpu=R120_READ(r105_cpu_serial);r120_failure.meta=R120_READ(r105_meta_slot);
    r120_failure.capacity=R120_READ(r81_slots);r120_failure.geometry=R120_READ(r81_queue);
    r120_failure.spare=spare;r120_failure.selected=selected;
    if(words)memcpy(r120_failure.q,words,sizeof r120_failure.q);
    for(unsigned i=0;i<R104_SLOTS;i++)r120_failure.owner[i]=R120_READ(r81_owner[i]);
    for(unsigned i=0;i<180;i++){
        r120_failure.slot_serial[i]=R120_READ(r93_serial[i]);r120_failure.pins[i]=R120_READ(r90_uses[i]);
        r120_failure.retired[i]=R120_READ(r90_retired[i]);r120_failure.dpb[i]=R120_READ(r90_ref_live[i]);
        r120_failure.has[i]=R120_READ(r75_has[i]);r120_failure.target[i]=R120_READ(r71_targets[i]);
        r120_failure.captured[i]=R120_READ(r71_captured[i]);
        if(id<180)r120_failure.refs[i]=R120_READ(r75_refs_for[id][i]);
    }
    __atomic_store_n(&r120_failure.state,2,__ATOMIC_RELEASE);
}
static void r120_dump(void){
    if(__atomic_load_n(&r120_failure.state,__ATOMIC_ACQUIRE)!=2){
        app_log("r120 first none cancelled=%u abort=%u",R120_READ(r88_cancelled),R120_READ(r71_abort));return;
    }
    const typeof(r120_failure) *f=&r120_failure;
    app_log("r120 FIRST worker=%s at=%s:%u function=%s code=%08lx id=%u serial=%u tick=%llu abort=%u cancel=%u",
        f->worker,f->file,f->line,f->func,(unsigned long)(u32)f->code,f->id,f->serial,f->tick,f->abort,f->cancel);
    app_log("r120 state pending=%u pending_id=%u geom=%u/%u drawn=%u consumed=%u published=%u plan=%u discover=%u cpu=%u meta=%u cap=%u queue=%u spare=%u selected=%u",
        f->pending,f->pending_id,f->head,f->tail,f->drawn,f->consumed,f->published,f->planned,f->discovered,f->cpu,f->meta,f->capacity,f->geometry,f->spare,f->selected);
    app_log("r120 snapshot retained; full diagnostic saved at player teardown");
}
void hy120_save(void){
    if(__atomic_load_n(&r120_failure.state,__ATOMIC_ACQUIRE)!=2)return;
    const typeof(r120_failure) *f=&r120_failure;
    char path[128];snprintf(path,sizeof path,DIR "/r120-failure-%llu.txt",f->tick);
    FILE *out=fopen(path,"w");
    if(!out){app_log("r120 snapshot save failed");return;}
    fprintf(out,"r120 FIRST worker=%s at=%s:%u function=%s code=%08lx id=%u serial=%u tick=%llu abort=%u cancel=%u\n",
        f->worker,f->file,f->line,f->func,(unsigned long)(u32)f->code,f->id,f->serial,f->tick,f->abort,f->cancel);
    if(r125_alloc.rc<0&&r125_alloc.serial==f->serial&&!strcmp(f->worker,"planner"))
        fprintf(out,R125_FORMAT "\n",R125_ARGS);
    fprintf(out,"pending=%u pending_id=%u geom=%u/%u drawn=%u consumed=%u published=%u plan=%u discover=%u cpu=%u meta=%u cap=%u queue=%u spare=%u selected=%u\n",
        f->pending,f->pending_id,f->head,f->tail,f->drawn,f->consumed,f->published,f->planned,f->discovered,f->cpu,f->meta,f->capacity,f->geometry,f->spare,f->selected);
    for(unsigned j=0;j<40;j++)fprintf(out,"ipc[%u]=%08lx\n",j,(unsigned long)f->q[j]);
    for(unsigned j=0;j<f->capacity&&j<R104_SLOTS;j++){
        unsigned i=f->owner[j];
        fprintf(out,"texture slot=%u owner=%u serial=%u\n",j,i,i<180?f->slot_serial[i]:0);
    }
    for(unsigned i=0;i<180;i++)if(f->slot_serial[i])fprintf(out,"picture id=%u serial=%u pins=%u retired=%u dpb=%u has=%u target=%u captured=%u required=%u\n",
        i,f->slot_serial[i],f->pins[i],f->retired[i],f->dpb[i],f->has[i],f->target[i],f->captured[i],f->refs[i]);
    int ok=!ferror(out);if(fclose(out))ok=0;
    app_log("r120 snapshot saved=%d path=%s",ok,path);
}

static u64 r86_pad_time;
static u32 r87_rows[180][240],r87_cols[180][800];
static unsigned r87_source_bad;
static void r87_compare(unsigned id){
    u32 rows[240],cols[800];
    for(unsigned y=0;y<240;y++)rows[y]=2166136261u;
    for(unsigned x=0;x<800;x++){
        u32 h=2166136261u;
        for(unsigned y=0;y<240;y++){
            u32 v=r75_read[x*240+239-y];
            rows[y]=(rows[y]^v)*16777619u;h=(h^v)*16777619u;
        }
        cols[x]=h;
    }
    if(r84_verify==1){memcpy(r87_rows[id],rows,sizeof rows);memcpy(r87_cols[id],cols,sizeof cols);return;}
    unsigned nr=0,nc=0,y0=240,y1=0,x0=800,x1=0;
    for(unsigned y=0;y<240;y++)if(rows[y]!=r87_rows[id][y]){if(!nr)y0=y;y1=y;nr++;}
    for(unsigned x=0;x<800;x++)if(cols[x]!=r87_cols[id][x]){if(!nc)x0=x;x1=x;nc++;}
    if(nr||nc)app_log("r87 diff id=%u rows=%u y=%u..%u cols=%u x=%u..%u",id,nr,y0,y1,nc,x0,x1);
}
static unsigned r85_transfer_bad,r85_src_bad,r85_src_hash[180],r85_rgb_hash[180],r85_rgb_bad;
static int r85_diag;
static void r85_capture(const char *kind,unsigned id,unsigned pass,const void *ptr,unsigned bytes){
    char path[128];snprintf(path,sizeof path,DIR "/r85-%s-%u-%03u.raw",kind,pass,id);
    FILE *f=fopen(path,"wb");if(f){fwrite(ptr,1,bytes,f);fclose(f);}
}
static u32 r85_rgb565_hash(const u16 *src){
    u32 h=2166136261u;for(unsigned y=0;y<224;y++)for(unsigned x=0;x<800;x++)h=(h^src[y*1024+x])*16777619u;return h;
}
static LightEvent r83_signal;
static int r83_abort(void){return __atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE);}
static int r83_pending_now(void){return __atomic_load_n(&r83_pending,__ATOMIC_ACQUIRE);}
static int r117_wait_upload(void){
    u64 t=svcGetSystemTick();
    while(r83_pending_now()){
        if(r83_abort())return 0;
        LightEvent_WaitTimeout(&r83_signal,1000000);
    }
    r83_mvd_wait+=svcGetSystemTick()-t;return !r83_abort();
}
static int r117_publish(unsigned id){
    if(r83_abort()||r83_pending_now()||id>=180||r71_targets[id])return R120_RET("native-output",id,-1,0);
    r83_src=r117_rgb;r83_id=id;
    __atomic_store_n(&r83_pending,1,__ATOMIC_RELEASE);return 1;
}

/* Exactly one spare outside the ten original mappings. Once detached,
 * decode may proceed, but the next exchange must wait for upload. */
static int r83_detach(r51_ctx *c,unsigned id,unsigned sel,u8 *src){
    u32 addr=c->q[2],chroma=c->q[3];
    if(vp_r120_stress==3&&r90_stream&&r93_serial[id]>=24)
        return R120_MVD(c,id,0xe1200001u,sel,0);
    if(sel==c->spare||chroma||id>=180||r71_targets[id])return R120_MVD(c,id,-1,sel,0);
    u64 t=svcGetSystemTick();
    while(r83_pending_now()){
        if(r83_abort()||(!r88_count&&svcGetSystemTick()-t>3ULL*SYSCLOCK_ARM11))return R120_MVD(c,id,-1,sel,0);
        LightEvent_WaitTimeout(&r83_signal,1000000);
    }
    r83_mvd_wait+=svcGetSystemTick()-t;
    u32 rc=r51_ipc(c,0x00210100,addr,0,r51_va(c->out[c->spare]),0,0,&c->exchange);
    if(rc!=R51_OK&&rc!=0)return R120_MVD(c,id,rc,sel,0);
    c->spare=sel;c->swaps++;
    r83_src=src;r83_id=id;
    if(r84_suite)r84_decoded[id]=svcGetSystemTick();
    __atomic_store_n(&r83_pending,1,__ATOMIC_RELEASE);
    return 1;
}

typedef struct {r51_ctx *c;const r51_case *s;const r51_packet *pack;} r83_args;
static void r83_producer(void *arg){
    r83_args *a=arg;
    int ok=1;
    for(unsigned i=0;i<r88_total()&&ok;i++){
        if(r83_abort()){ok=0;break;}
        if(!r71_targets[i])ok=r51_feed(a->c,a->s,a->pack+i,i);
        __atomic_store_n(&r71_frontier,i+1,__ATOMIC_RELEASE);
        LightEvent_Signal(&r71_event);
    }
    if(ok)ok=r51_pop(a->c,a->s,1);
    if(!ok)__atomic_store_n(&r71_abort,1,__ATOMIC_RELEASE);
    r83_mvd_end=svcGetSystemTick();
    __atomic_store_n(&r83_done,1,__ATOMIC_RELEASE);
}

/* Last use includes the reference's own display, which can follow
 * presentation of B pictures predicted from it. */
static int r83_plan_order(void){
    unsigned n=0;
    for(unsigned p=0;p<r88_total();p++){
        unsigned id=r88_order_at(p);
        r83_last[id]=r83_rank[id]=p;
        if(r71_targets[id]&&(n>=(unsigned)r71_count||r81_ids[n++]!=id))return 0;
    }
    for(unsigned i=0;i<r88_total();i++)if(r71_targets[i])
        for(unsigned j=0;j<i;j++)if(r75_refs_for[i][j]&&r83_last[j]<r83_rank[i])
            r83_last[j]=r83_rank[i];
    return n==(unsigned)r71_count;
}
static int r83_upload(void){
    unsigned slot=r81_slots,live=0,id=r83_id;
    unsigned free_vram=0,free_linear=0,last_linear=r81_slots,last_vram=r81_slots;
    struct r118c_life *life=r118c_row(id);
    if(r75_has[id]||(r90_stream?r90_retired[id]:r83_rank[id]<r83_position))return R120_RET("gpu",id,-1,-1);
    for(unsigned j=0;j<r81_slots;j++){
        unsigned old=r81_owner[j];
        if(old<180&&(r90_stream?(r90_retired[old]&&!r90_ref_live[old]&&!r90_uses[old]):r83_last[old]<r83_position)){
            struct r118c_life *ret=r118c_row(old);
            if(ret)ret->reclaim=svcGetSystemTick();
            r75_has[old]=0;r81_owner[j]=180;
        }
        if(r81_owner[j]<180)live++;
        else {
            slot=j;
            if(j>=r81_slots-r84_vram){free_vram++;last_vram=j;}
            else {free_linear++;last_linear=j;}
        }
    }
    if(slot==r81_slots){if(r90_stream){r105_texture_full=1;if(r119_requested)r119_stats.full++;}return 0;}
    /* Policy 1 prioritizes references with known outstanding uses, and
     * reserves one VRAM slot for them when uploading non-reference pictures.
     * Policy 2 uses VRAM for likely short-lived textures, keeping a single
     * slot free for them while longer-lived references spill to LINEAR.
     * Neither policy delays uploads or changes existing retirement rules. */
    int prefer=1;
    if(r90_stream&&r118c_policy==1&&r71_disposable[id]&&!r90_uses[id]&&free_vram<=1&&free_linear)prefer=0;
    if(r90_stream&&r118c_policy==2&&(!r71_disposable[id]||r90_uses[id])&&free_vram<=1&&free_linear)prefer=0;
    if(!prefer&&last_linear<r81_slots)slot=last_linear;
    else if(last_vram<r81_slots)slot=last_vram;
    if(life){
        life->slot=slot;life->live=live;life->live_vram=r84_vram-free_vram;
        life->ready=r88_published-r83_position;
        life->geometry=__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE)-r81_drawn;
        life->planned=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE)-r83_position;
        life->uses=r90_uses[id];life->dpb=r90_ref_live[id];life->free_vram=free_vram;life->free_linear=free_linear;life->prefer_vram=prefer;
    }
    r105_texture_full=0;
    r156_row *tr=r156_at(r90_stream?r93_serial[id]:0);
    if(tr){tr->upload_begin=r156_stamp();tr->texture_live=live;tr->upload_vram=slot>=r81_slots-r84_vram;}
    u64 t=svcGetSystemTick();
    unsigned height=224;
    if(r86_pad){
        /* Detached output has 8 additional owned rows in this QA mode.
         * MVD sees only its original 224-row registered extent. CPU
         * reads the final visible row after invalidating it, replicates
         * it below the image, flushes only the extra rows, then uploads
         * all 232 rows in one tile-aligned transfer. */
        const unsigned row=1024*2;
        u8 *last=r83_src+223*row,*pad=last+row;
        if(r87_pad){
            /* Initialize all right-hand texture padding. The detached
             * source is exclusively owned until upload completes. */
            {Result e=svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)r83_src,224*row);if(R_FAILED(e))return R120_RET("gpu",id,e,-1);}
            if(r84_verify){
                u32 h=r85_rgb565_hash((u16*)r83_src);
                if(r84_verify==1)r85_src_hash[id]=h;else r87_source_bad+=h!=r85_src_hash[id];
            }
            for(unsigned y=0;y<224;y++){
                u16 *r=(u16*)(r83_src+y*row);u16 v=r[799];
                for(unsigned x=800;x<1024;x++)r[x]=v;
            }
        }else {Result e=svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)last,row);if(R_FAILED(e))return R120_RET("gpu",id,e,-1);}
        for(unsigned j=0;j<8;j++)memcpy(pad+j*row,last,row);
        if(r87_pad){
            {Result e=GSPGPU_FlushDataCache(r83_src,232*row);if(R_FAILED(e))return R120_RET("gpu",id,e,-1);}
        }else {Result e=GSPGPU_FlushDataCache(pad,8*row);if(R_FAILED(e))return R120_RET("gpu",id,e,-1);}
        height=232;r86_pad_time+=svcGetSystemTick()-t;t=svcGetSystemTick();
    }
    struct r118_row *r118=r118_row(r90_stream?r93_serial[id]:0);
    if(r118){r118->upload_begin=t;r118->upload_bytes=1024*height*2;r118->upload_vram=slot>=r81_slots-r84_vram;}
    C3D_SyncDisplayTransfer((u32*)r83_src,GX_BUFFER_DIM(1024,height),r81_pool[slot].data,
        GX_BUFFER_DIM(1024,height),GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(1)|
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB565)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB565));
    C3Di_RenderQueueWaitDone();
    u64 transfer=svcGetSystemTick()-t;
    r83_upload_time+=transfer;
    if(r132_mode)r132_cache_note(1,transfer,1024*height*2);
    if(r119_requested&&r90_stream){
        unsigned v=slot>=r81_slots-r84_vram;
        r119_stats.uploads[v]++;r119_stats.ticks[v]+=transfer;r119_residency[id]=v;
        if(live+1>r119_stats.peak)r119_stats.peak=live+1;
    }
    if(r118)r118->upload_end=svcGetSystemTick();
    if(r85_diag){
        {Result e=svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)r83_src,1024*224*2);if(R_FAILED(e))return R120_RET("gpu",id,e,-1);}
        u32 a=r85_rgb565_hash((u16*)r83_src);
        if(r84_verify==1)r85_src_hash[id]=a;else r85_src_bad+=a!=r85_src_hash[id];
        C3D_SyncDisplayTransfer(r81_pool[slot].data,GX_BUFFER_DIM(1024,224),r75_read,GX_BUFFER_DIM(1024,224),
            GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB565)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB565));
        C3Di_RenderQueueWaitDone();
        {Result e=svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)r75_read,1024*224*2);if(R_FAILED(e))return R120_RET("gpu",id,e,-1);}
        u32 b=r85_rgb565_hash((u16*)r75_read);
        if(a!=b){
            r85_transfer_bad++;
            if(r85_transfer_bad<=2){
                r85_capture("src",id,r84_verify,r83_src,1024*224*2);
                r85_capture("tex",id,r84_verify,r75_read,1024*224*2);
            }
        }
        if(id<3)app_log("r85 texture id=%u slot=%u vram=%d source=%08lx read=%08lx",id,slot,slot>=r81_slots-r84_vram,a,b);
    }
    if(tr)tr->upload_end=r156_stamp();
    r81_owner[slot]=id;r75_tex[id]=r81_pool[slot];r75_has[id]=1;
    if(r90_stream)r105_tex_ms[id]=(unsigned)osGetTime();
    if(r116_mode&&r90_stream&&r93_serial[id]&&r93_serial[id]<=512)r116_tex[r93_serial[id]-1]=svcGetSystemTick();
    if(live+1>r81_peaktex)r81_peaktex=live+1;
    r81_uploads++;
    if(r84_suite){
        r84_uploaded[id]=svcGetSystemTick();
        r84_vram_uploads+=slot>=r81_slots-r84_vram;
    }
    __atomic_store_n(&r83_pending,0,__ATOMIC_RELEASE);
    LightEvent_Signal(&r83_signal);
    return 1;
}
static int r83_ready_now(unsigned id){
    if(!r71_targets[id])return r75_has[id]!=0;
    if(r81_drawn==__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE))return 0;
    r81_job *job=&r81_jobs[r81_drawn%r81_queue];
    if(job->id!=id)return -1;
    for(unsigned j=0;j<id;j++)if(r75_refs_for[id][j]&&!r75_has[j])return 0;
    return 1;
}
static int r83_draw(unsigned id){
    if(r71_targets[id]){
        r81_job *job=&r81_jobs[r81_drawn%r81_queue];
        if(r84_mode!=2&&!r80_draw_list(r131c_job_rect(job),job->n))return 0;
        if(job->n>r81_maxrect)r81_maxrect=job->n;
        r81_drawn++;
        __atomic_store_n(&r81_head,r81_drawn,__ATOMIC_RELEASE);
    }else{
        r75_rect rect={.k={.a=id,.b=id,.w=64},.w=480,.h=272};
        if(r84_mode!=2&&!r80_draw_list(&rect,1))return 0;
    }
    return 1;
}

static int r83_play(r51_ctx *c,const r51_case *s,const r51_packet *pack,u64 start){
    r83_args args={c,s,pack};
    r83_position=r83_pending=r83_done=0;
    r83_mvd_wait=r83_upload_time=r83_mvd_end=r83_end=0;
    r84_vram_uploads=r84_fb_checks=r84_fb_bad=r85_transfer_bad=r85_src_bad=r85_rgb_bad=0;r86_pad_time=0;r87_source_bad=0;
    memset(r84_job_ready,0,sizeof r84_job_ready);memset(r84_uploaded,0,sizeof r84_uploaded);
    memset(r84_decoded,0,sizeof r84_decoded);
    LightEvent_Init(&r83_signal,RESET_ONESHOT);
    if(!r83_plan_order())return 0;
    Thread thread=threadCreate(r83_producer,&args,96*1024,0x2f,-2,false);
    if(!thread)return 0;
    const u64 hz=SYSCLOCK_ARM11;
    u64 origin=start+hz*r83_lead/1000,first=0,last=0,progress=start;
    unsigned misses=0,late=0,under=0,gaps=0,observed=0;
    s32 worst=0;
    int ok=1;
    while(r83_position<180&&ok){
        unsigned p=r83_position,id=r83_order[p];
        u64 due=origin+hz*p/30,now=svcGetSystemTick();
        if(r83_abort()||now-progress>3*hz){ok=0;break;}
        int ready=r83_ready_now(id);
        if(ready<0){ok=0;break;}
        /* Start close to the requested refresh. Never overwrite a pending flip. */
        u64 advance=hz*(r71_targets[id]?10:4)/1000;
        if(!ready||now+advance<due||gspIsPresentPending(GFX_TOP)){
            if(r83_pending_now()){
                int sent=r83_upload();
                if(sent<0){ok=0;break;}
                if(sent)continue;
            }
            svcSleepThread(500000);
            continue;
        }
        hidScanInput();
        if((hidKeysDown()&KEY_B)||!aptMainLoop()){ok=0;break;}
        r83_ready[p]=(s32)(((s64)now-(s64)due)*1000000/(s64)hz);
        under+=now>due;
        if(!r83_draw(id)){ok=0;break;}
        /* Separate verification runs compare the actual rendered target,
         * not texture addresses. Check every 15th position plus all
         * assisted frames. Readback is excluded from timed variants. */
        if(r84_verify&&(p%15==0||r71_targets[id])){
            C3Di_RenderQueueWaitDone();
            C3D_SyncDisplayTransfer(r75_rt->frameBuf.colorBuf,GX_BUFFER_DIM(240,800),r75_read,
                GX_BUFFER_DIM(240,800),GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8));
            C3Di_RenderQueueWaitDone();
            if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)r75_read,240*800*4))){ok=0;break;}
            u32 h=2166136261u;for(unsigned i=0;i<240*800;i++)h=(h^r75_read[i])*16777619u;
            if(r84_verify==1)r84_fb_hash[id]=h;
            else r84_fb_bad+=r84_fb_hash[id]!=h;
            if(r85_diag){
                u32 rgb=2166136261u;
                for(unsigned i=0;i<240*800;i++)rgb=(rgb^(r75_read[i]&0xffffff00u))*16777619u;
                if(r84_verify==1)r85_rgb_hash[id]=rgb;else r85_rgb_bad+=r85_rgb_hash[id]!=rgb;
                if(p<30)r85_capture("fb",id,r84_verify,r75_read,240*800*4);
                if(p<30)app_log("r85 frame id=%u p=%u hash=%08lx rgb=%08lx expected=%08lx",id,p,h,rgb,r85_rgb_hash[id]);
            }
            if(r87_pad)r87_compare(id);
            r84_fb_checks++;
        }
        /* Record the first observation of GSP having consumed the flip.
         * This is a host-side estimate, not a sensor on the LCD. */
        if(gspIsPresentPending(GFX_TOP))observed++;
        while(gspIsPresentPending(GFX_TOP)){
            if(svcGetSystemTick()-now>hz){ok=0;break;}
            if(r83_pending_now()){
                int sent=r83_upload();
                if(sent<0){ok=0;break;}
                if(sent)continue;
            }
            svcSleepThread(400000);
        }
        if(!ok)break;
        progress=svcGetSystemTick();
        if(!p)first=progress;
        else gaps+=progress-last>hz*45/1000;
        last=progress;
        s32 us=(s32)(((s64)last-(s64)due)*1000000/(s64)hz);
        r83_lag[p]=us;if(us>worst)worst=us;
        late+=us>16667;misses+=us>33333;
        r83_position++;
    }
    if(!ok){__atomic_store_n(&r71_abort,1,__ATOMIC_RELEASE);LightEvent_Signal(&r83_signal);LightEvent_Signal(&r71_event);}
    if(threadJoin(thread,5000000000ULL)!=0)svcExitProcess();
    threadFree(thread);
    r83_end=svcGetSystemTick();
    ok=ok&&!r83_abort()&&r83_done&&!r83_pending_now()&&r83_position==180&&
       r81_drawn==(unsigned)r71_count&&r81_uploads==180-r81_drawn&&c->swaps==r81_uploads;
    if(r86_pad)app_log("r86 padding ms=%.3f",r51_ms(r86_pad_time));
    if(r87_pad){
        app_log("r87 source mismatches=%u",r87_source_bad);
        ok=ok&&!r87_source_bad;
    }
    if(r84_suite){
        unsigned n=0;u64 upload_lag=0,cpu_latest=0,raw_latest=0,upload_latest=0;
        for(unsigned id=0;id<180;id++){
            if(r71_targets[id]){if(r84_job_ready[id]>cpu_latest)cpu_latest=r84_job_ready[id];}
            else if(r84_uploaded[id]>=r84_decoded[id]&&r84_decoded[id]){
                upload_lag+=r84_uploaded[id]-r84_decoded[id];n++;
                if(r84_decoded[id]>raw_latest)raw_latest=r84_decoded[id];
                if(r84_uploaded[id]>upload_latest)upload_latest=r84_uploaded[id];
            }
        }
        if(r85_diag)app_log("r85 diagnostic src_bad=%u transfer_bad=%u rgb_bad=%u full_bad=%u",r85_src_bad,r85_transfer_bad,r85_rgb_bad,r84_fb_bad);
        if(!r85_diag)ok=ok&&!r84_fb_bad;
        /* diagnostic results are reported separately from logical pipeline completion */
        app_log("r84 stages mode=%u verify=%u vram_uploads=%u checks=%u mismatches=%u raw_ready_ms=%.3f upload_ready_ms=%.3f geometry_ready_ms=%.3f mean_upload_delay_ms=%.3f",
            r84_mode,r84_verify,r84_vram_uploads,r84_fb_checks,r84_fb_bad,
            raw_latest?r51_ms(raw_latest-start):0,upload_latest?r51_ms(upload_latest-start):0,
            cpu_latest?r51_ms(cpu_latest-start):0,n?r51_ms(upload_lag)/n:0);
    }
    app_log("r83 play n=%d lead=%u ok=%d shown=%u orig=%u pred=%u pending=%u late16=%u late33=%u gaps45=%u start_late=%u worst_us=%ld first_ms=%.2f last_ms=%.2f fps=%.3f",
        r71_count,r83_lead,ok,r83_position,r83_position-r81_drawn,r81_drawn,observed,late,misses,gaps,under,(long)worst,
        first?r51_ms(first-start):0,last?r51_ms(last-start):0,last>first?(r83_position-1)*1000.0/r51_ms(last-first):0);
    app_log("r83 stages producer=%.2f handoff=%.2f uploads=%.2f swap=%.2f done=%.2f",r51_ms(r83_mvd_end-start),
        r51_ms(r83_mvd_wait),r51_ms(r83_upload_time),r51_ms(c->exchange),r51_ms(r83_end-start));
    for(unsigned p=0;p+30<=r83_position;p+=30){
        unsigned missed=0;
        for(unsigned j=p;j<p+30;j++)missed+=r83_lag[j]>33333;
        app_log("r83 window end=%u start_us=%ld lag_us=%ld late33=%u",p+30,(long)r83_ready[p+29],(long)r83_lag[p+29],missed);
    }
    return ok;
}
