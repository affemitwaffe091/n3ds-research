/* One CPU geometry producer, one MVD/GPU consumer. Only copied rectangles
 * cross the queue. GPU resources and reference retirement stay on main. */
enum { R81_SLOTS=16, R81_QUEUE=8, R104_SLOTS=48 };
static unsigned r81_slots=R81_SLOTS,r81_queue=R81_QUEUE;
#include "r131_geometry.h"
typedef struct { unsigned id,n,overflow; r75_rect rect[R80_LIMIT]; } r81_job;
static r75_rect *r131c_overflow[R131C_OVERFLOW_SLOTS];
static unsigned r131c_ticket[R131C_OVERFLOW_SLOTS];
static unsigned r131c_peak_rect,r131c_peak_native,r131c_peak_complex,r131c_peak_blend,r131c_peak_objects;
static unsigned r131c_large,r131c_peak_overflow,r131c_waits,r131c_batches,r131c_batch_pictures;
static r75_rect *r131c_job_rect(r81_job *j){
    return j->overflow?r131c_overflow[j->overflow-1]:j->rect;
}
static void r131c_free_overflow(void){
    for(unsigned i=0;i<R131C_OVERFLOW_SLOTS;i++){free(r131c_overflow[i]);r131c_overflow[i]=NULL;}
}
static int r131c_prepare_overflow(void){
    for(unsigned i=0;i<R131C_OVERFLOW_SLOTS;i++){
        r131c_overflow[i]=malloc(R75_MAXRECT*sizeof(r75_rect));
        if(!r131c_overflow[i]){r131c_free_overflow();return 0;}
    }
    return 1;
}
static r81_job *r81_jobs;
static unsigned r81_head,r81_tail,r81_peakq,r81_peaktex,r81_uploads,r81_drawn;
static unsigned r81_owner[R104_SLOTS],r81_last[180],r81_ids[180];
static C3D_Tex r81_pool[R104_SLOTS];
static unsigned r81_allocated;
static unsigned r84_vram,r84_mode,r84_suite,r84_verify,r86_pad,r87_pad;
static u64 r84_job_ready[180],r84_uploaded[180],r84_decoded[180];
static unsigned r84_fb_hash[180],r84_fb_checks,r84_fb_bad;
static int r81_async,r81_verify_grid;
static u64 r82_stall;
static unsigned r82_stalls;
static u64 r81_wait,r81_producer_wait,r81_geometry_copy;
static unsigned r81_maxrect;
static int r81_publish(unsigned id){
    unsigned predicate=r131c_predicate(r78_nrect,r78_native,r78_complex,R80_LIMIT);
    r131c_draw_count draws={0};
    if(r78_nrect<=R75_MAXRECT)draws=r131c_draws(r75_rects,r78_nrect);
    if(r78_nrect>r131c_peak_rect)r131c_peak_rect=r78_nrect;
    if(r78_native>r131c_peak_native)r131c_peak_native=r78_native;
    if(r78_complex>r131c_peak_complex)r131c_peak_complex=r78_complex;
    if(draws.blend>r131c_peak_blend)r131c_peak_blend=draws.blend;
    if(draws.objects>r131c_peak_objects)r131c_peak_objects=draws.objects;
    if(predicate){
        app_log("r131c geometry predicate=%u serial=%u id=%u rect=%u native=%u complex=%u opaque=%u blended=%u objects=%u head=%u tail=%u",
            predicate,r90_stream?r93_serial[id]:0,id,r78_nrect,r78_native,r78_complex,draws.opaque,draws.blend,draws.objects,
            __atomic_load_n(&r81_head,__ATOMIC_ACQUIRE),__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE));
        if(predicate!=R131C_GEOM_LIMIT||!r90_stream||!r131c_overflow[0])return R120_RET("cpu",id,-1,0);
    }
    if(r81_verify_grid){
        unsigned covered=0;
        for(unsigned j=0;j<r78_nrect;j++){
            const r75_rect *r=&r75_rects[j];
            if(!r->w||!r->h||r->x+r->w>480||r->y+r->h>272)return R120_RET("cpu",id,-1,0);
            for(unsigned y=r->y;y<r->y+r->h;y++)for(unsigned x=r->x;x<r->x+r->w;x++){
                r75_key *k=&r75_grid[y*480+x];
                if(!r75_eq(*k,r->k))return R120_RET("cpu",id,-1,0);
                k->a=255;covered++;
            }
        }
        if(covered!=130560)return R120_RET("cpu",id,-1,0);
    }
    if(r90_stream&&(r95_geometry_check||r133_probe||r144_arm)){
        uint32_t g=2166136261u;
        if(r95_geometry_check){
            r95_geometry_hash=(r95_geometry_hash^r93_serial[id])*16777619u;
            r95_geometry_hash=(r95_geometry_hash^r78_nrect)*16777619u;
        }
        if(r133_probe||r144_arm)g=(g^r78_nrect)*16777619u;
        for(unsigned j=0;j<r78_nrect;j++){
            const r75_rect *r=&r75_rects[j];
            if(r->k.a>=180||r->k.b>=180)return R120_RET("cpu",id,-1,0);
            const unsigned v[]={r->x,r->y,r->w,r->h,r93_serial[r->k.a],r93_serial[r->k.b],
                (uint16_t)r->k.dx[0],(uint16_t)r->k.dx[1],(uint16_t)r->k.dy[0],(uint16_t)r->k.dy[1],r->k.w};
            for(unsigned k=0;k<sizeof v/sizeof *v;k++){
                if(r95_geometry_check)r95_geometry_hash=(r95_geometry_hash^v[k])*16777619u;
                if(r133_probe||r144_arm)g=(g^v[k])*16777619u;
            }
        }
        if(r133_probe||r144_arm){r133_geometry_hash=g;r133_geometry_rects=r78_nrect;}
    }
    unsigned tail=__atomic_load_n(&r81_tail,__ATOMIC_RELAXED),head;
    u64 t=svcGetSystemTick();
    while(tail-(head=__atomic_load_n(&r81_head,__ATOMIC_ACQUIRE))>=r81_queue){
        __atomic_store_n(&r104_geometry_waiting,1,__ATOMIC_RELEASE);
        if(__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE)||(!r88_live_wait&&svcGetSystemTick()-t>3ULL*SYSCLOCK_ARM11))return R120_RET("cpu",id,-1,0);
        svcSleepThread(500000);
    }
    __atomic_store_n(&r104_geometry_waiting,0,__ATOMIC_RELEASE);
    if((!r90_stream&&tail>=(unsigned)r71_count)||id!=r81_ids[tail%180])return R120_RET("cpu",id,-1,0);
    r81_producer_wait+=svcGetSystemTick()-t;
    if(tail-head+1>r81_peakq)r81_peakq=tail-head+1;
    t=svcGetSystemTick();
    r81_job *job=&r81_jobs[tail%r81_queue];
    job->n=r78_nrect;job->id=id;job->overflow=0;
    if(predicate==R131C_GEOM_LIMIT){
        unsigned index=R131C_OVERFLOW_SLOTS;
        u64 begin=svcGetSystemTick();
        for(;;){
            head=__atomic_load_n(&r81_head,__ATOMIC_ACQUIRE);
            unsigned occupied=0;
            for(unsigned i=0;i<R131C_OVERFLOW_SLOTS;i++){
                if(r131c_ticket_live(r131c_ticket[i],head,tail))occupied++;
                else index=i;
            }
            if(index<R131C_OVERFLOW_SLOTS){
                if(occupied+1>r131c_peak_overflow)r131c_peak_overflow=occupied+1;
                break;
            }
            /* Do not introduce unbounded circular waits on exceptional storage. */
            if(__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE))return 0;
            if(svcGetSystemTick()-begin>3ULL*SYSCLOCK_ARM11){
                app_log("r131c overflow wait exhausted serial=%u head=%u tail=%u",r93_serial[id],head,tail);
                return R120_RET("cpu-overflow",id,-1,0);
            }
            r131c_waits++;svcSleepThread(500000);
        }
        job->overflow=index+1;r131c_ticket[index]=tail;r131c_large++;
    }
    memcpy(r131c_job_rect(job),r75_rects,job->n*sizeof *r75_rects);
    struct r118_row *r118=r118_row(r90_stream?r93_serial[id]:0);
    if(r118){r118->rect_bytes=job->n*sizeof *r75_rects;r118->rect_copy_ticks=svcGetSystemTick()-t;}
    r81_geometry_copy+=svcGetSystemTick()-t;
    if(r84_suite)r84_job_ready[id]=svcGetSystemTick();
    if(r90_stream)__atomic_store_n(&r105_geom_ms[id],(unsigned)osGetTime(),__ATOMIC_RELEASE);
    __atomic_store_n(&r81_tail,tail+1,__ATOMIC_RELEASE);
    return 1;
}
static void r81_fence(void){
    if(!r81_pending)return;
    u64 t=svcGetSystemTick();C3Di_RenderQueueWaitDone();r81_pending=0;
    r81_wait+=svcGetSystemTick()-t;
}
/* Next upload or draw waits before reusing a descriptor or pixel buffer.
 * Defer the fence across MVD work only. */
static int r81_drain(int all){
    u64 t=svcGetSystemTick();
    for(;;){
        unsigned head=__atomic_load_n(&r81_head,__ATOMIC_RELAXED);
        if(head==(unsigned)r71_count)return 1;
        if(__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE))return 0;
        if(head==__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE)){
            if(!all)return 1;
            if(svcGetSystemTick()-t>5ULL*SYSCLOCK_ARM11)return 0;
            svcSleepThread(500000);continue;
        }
        r81_job *job=&r81_jobs[head%r81_queue];
        unsigned id=job->id;
        if(id!=r81_ids[head])return 0;
        for(unsigned i=0;i<id;i++)if(r75_refs_for[id][i]&&!r75_has[i])return !all;
        r81_fence();
        if(!r80_draw_list(r131c_job_rect(job),job->n))return 0;
        if(job->n>r81_maxrect)r81_maxrect=job->n;
        ++r81_drawn;
        __atomic_store_n(&r81_head,head+1,__ATOMIC_RELEASE);
        t=svcGetSystemTick();
        if(!all)return 1;
    }
}
static int r81_upload(unsigned id,const u8 *src,unsigned pitch){
    if(id>=180||pitch!=1024)return 0;
    if(!r81_last[id])return 1;
    unsigned slot=r81_slots,live;
    u64 begin=svcGetSystemTick();
    int stalled=0;
    for(;;){
        r81_fence();
        live=0;
        for(unsigned j=0;j<r81_slots;j++){
            unsigned old=r81_owner[j];
            if(old<180&&r81_last[old]<=r81_drawn){
                r75_has[old]=0;r81_owner[j]=180;
            }
            if(r81_owner[j]<180)live++;
            else slot=j;
        }
        if(slot<r81_slots)break;
        /* The MVD output remains selected. Do not feed again until a
         * completed draw frees space. If the oldest job itself requires
         * an unpublished texture, abort instead of waiting in a cycle. */
        if(!stalled){stalled=1;r82_stalls++;}
        if(r81_drawn>=(unsigned)r71_count||svcGetSystemTick()-begin>3ULL*SYSCLOCK_ARM11)return 0;
        unsigned next=r81_ids[r81_drawn];
        for(unsigned i=0;i<next;i++)if(r75_refs_for[next][i]&&!r75_has[i]){
            app_log("r82 blocked job=%u missing=%u upload=%u",next,i,id);return 0;
        }
        unsigned old=r81_drawn;
        if(!r81_drain(0))return 0;
        if(r81_drawn==old)svcSleepThread(500000);
    }
    if(stalled)r82_stall+=svcGetSystemTick()-begin;
    if(live+1>r81_peaktex)r81_peaktex=live+1;
    u64 t=svcGetSystemTick();
    C3D_SyncDisplayTransfer((u32*)src,GX_BUFFER_DIM(1024,224),r81_pool[slot].data,
        GX_BUFFER_DIM(1024,224),GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(1)|
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB565)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB565));
    C3Di_RenderQueueWaitDone();
    r75_transfer+=svcGetSystemTick()-t;
    r81_owner[slot]=id;r75_tex[id]=r81_pool[slot];r75_has[id]=1;r81_uploads++;
    return 1;
}
static int r81_reset(unsigned count,int async,int grid){
    memset(r75_has,0,sizeof r75_has);memset(r81_last,0,sizeof r81_last);
    for(unsigned i=0;i<r81_slots;i++)r81_owner[i]=180;
    unsigned n=0;
    for(unsigned i=0;i<r73_n;i++)if(r71_targets[i]){
        r81_ids[n++]=i;
        for(unsigned j=0;j<r73_n;j++)if(r75_refs_for[i][j]){
            if(j>=i||r71_disposable[j])return 0;
            r81_last[j]=n;
        }
    }
    if(n!=count)return 0;
    r82_stall=r82_stalls=0;
    r81_drawn=r81_uploads=r81_peakq=r81_peaktex=r81_head=r81_tail=r81_maxrect=0;
    for(unsigned i=0;i<R131C_OVERFLOW_SLOTS;i++)r131c_ticket[i]=~0u;
    r131c_peak_rect=r131c_peak_native=r131c_peak_complex=r131c_peak_blend=r131c_peak_objects=0;
    r131c_large=r131c_peak_overflow=r131c_waits=r131c_batches=r131c_batch_pictures=0;
    r81_wait=r81_producer_wait=r81_geometry_copy=r75_transfer=r75_gpu=r80_submit=r80_prepare=0;
    r80_draws=r80_groups_used=0;
    r81_async=r81_defer=async;r81_verify_grid=grid;
    r78_mode=grid?1:2;r75_mode=2;r74_flags=3;r80_timed=r80_bins=1;
    return 1;
}
static int r81_setup(void){
    if(!r75_setup())return 0;
    r81_jobs=malloc(r81_queue*sizeof *r81_jobs);
    if(!r81_jobs)return 0;
    for(unsigned i=0;i<r81_slots;i++){
        if(!C3D_TexInit(&r81_pool[i],1024,256,GPU_RGB565))return 0;
        ++r81_allocated;
        C3D_TexSetFilter(&r81_pool[i],GPU_LINEAR,GPU_LINEAR);
        C3D_TexSetWrap(&r81_pool[i],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    }
    return 1;
}
/* All prior workers joined and GPU fenced before changing backing memory.
 * Highest slot indices are preferentially used by r83_upload. */
static int r84_pool(unsigned count){
    if(count>8||r81_allocated!=r81_slots)return 0;
    C3D_FrameSync();C3Di_RenderQueueWaitDone();
    for(unsigned i=r81_slots-8;i<r81_slots;i++){
        int was=i>=r81_slots-r84_vram,want=i>=r81_slots-count;
        if(was==want)continue;
        C3D_TexDelete(&r81_pool[i]);
        memset(&r81_pool[i],0,sizeof r81_pool[i]);
        if(!(want?C3D_TexInitVRAM(&r81_pool[i],1024,256,GPU_RGB565):
                   C3D_TexInit(&r81_pool[i],1024,256,GPU_RGB565))){
            /* Restore the old allocation, or abort process safely rather
             * than leave a partially initialized pool to subsequent QA. */
            if(!(was?C3D_TexInitVRAM(&r81_pool[i],1024,256,GPU_RGB565):
                      C3D_TexInit(&r81_pool[i],1024,256,GPU_RGB565)))svcExitProcess();
            return 0;
        }
        C3D_TexSetFilter(&r81_pool[i],GPU_LINEAR,GPU_LINEAR);
        C3D_TexSetWrap(&r81_pool[i],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    }
    r84_vram=count;
    app_log("r84 pool vram=%u linear_free=%lu vram_free=%lu",count,(u32)linearSpaceFree(),(u32)vramSpaceFree());
    return 1;
}
static void r81_cleanup(void){
    r81_fence();memset(r75_has,0,sizeof r75_has);
    while(r81_allocated)C3D_TexDelete(&r81_pool[--r81_allocated]);
    free(r81_jobs);r81_jobs=NULL;
    r75_cleanup();
}
