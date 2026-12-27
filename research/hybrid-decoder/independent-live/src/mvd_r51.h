/* Isolated no-skip IPC bench. Only invoked by one-shot local QA file.
 * No patches, MMIO or raw PP output formats. All surfaces client-owned. */
#include "../vp/h264_access.h"
#include "../vp/hybrid88.h"
#include <citro3d.h>
#ifdef ANI_G1_LIVE
#include "g1_live_client.h"
#endif
#include "mvd_r63.h"
#include "mvd_r75.h"
#include "mvd_r81.h"
#define R51_N 180
#define R51_CAP (384u*1024u)
#define R51_OK 0x17000u
#define R51_PIC 0x17002u
#define R51_HDR 0x17004u
typedef struct { const char *name; unsigned tiles,w,h,pitch,swap,standalone; } r51_case;
typedef struct { const unsigned char *data; unsigned n,type; } r51_packet;
typedef struct {
    Handle h;
#ifdef ANI_G1_LIVE
    g1l_client independent;
#endif
    u32 q[40]; u64 times[3],stage[3],max[3]; unsigned counts[3];
    u8 *work,*input,*out[11],*gpu;
    unsigned spare,detached_id,detached_hash,swaps,stable,gpu_ok;
    u64 exchange,transfer,ownership; unsigned worksize,bytes,payload;
    unsigned submitted,frames,damage,layouts[2],seen[R51_N],hash[R51_N];
    unsigned converted,omitted;u64 pp_config,pp_run;
    u64 pop,select,copy,decode,wall; unsigned calls;
    int init,dec,pp,link; MVDSTD_Config cfg;
} r51_ctx;
static double r51_ms(u64 x){return x*1000.0/SYSCLOCK_ARM11;}
static u32 r51_va(void *p){return (u32)osConvertOldLINEARMemToNew(p);}
static u32 r51_ipc(r51_ctx *c,u32 h,u32 a,u32 b,u32 d,u32 e,u32 f,u64 *timer){
    u32 *q=getThreadCommandBuffer(); unsigned n=(h>>6)&63;
    q[0]=h;q[1]=a;q[2]=b;q[3]=d;q[4]=e;q[5]=f;
    if((h&63)!=0){q[n+1]=IPC_Desc_SharedHandles(1);q[n+2]=CUR_PROCESS_HANDLE;}
    if(h==0x1e0044){q[4]=IPC_Desc_Buffer(sizeof(c->cfg),IPC_BUFFER_R);q[5]=(u32)&c->cfg;}
    u64 t=svcGetSystemTick();Result rc=svcSendSyncRequest(c->h);
    u64 elapsed=svcGetSystemTick()-t;
    if(timer)*timer+=elapsed;
    if(r90_stream&&h==0x80142){
        struct r118_row *r118=r118_row(e+1);
        if(r118){
            if(!r118->ipc_calls)r118->ipc_first=t;
            r118->ipc_last=t+elapsed;r118->ipc_ticks+=elapsed;r118->ipc_calls++;
        }
    }
    if(vp_r108_enable&&r90_stream&&h==0x80142){
        __atomic_add_fetch(&vp_r108_mvd_us,(unsigned)(elapsed*1000000ULL/SYSCLOCK_ARM11),__ATOMIC_RELAXED);
        __atomic_add_fetch(&vp_r108_mvd_calls,1,__ATOMIC_RELAXED);
    }
    memset(c->q,0,sizeof c->q);
    if(R_FAILED(rc))return (u32)rc;
    unsigned words=((q[0]>>6)&63)+(q[0]&63)+1;
    if(words>40)words=40;
    memcpy(c->q,q,words*4);
    return q[1];
}
#define R51_CMD(h,a) r51_ipc(c,h,a,0,0,0,0,NULL)
static int r51_register(r51_ctx *c){
    u32 *q=getThreadCommandBuffer();q[0]=0x001f0902;q[1]=10;
    for(unsigned i=0;i<17;i++){q[2+2*i]=i<10?r51_va(c->out[i]):0;q[3+2*i]=0;}
    q[36]=c->payload;q[37]=IPC_Desc_SharedHandles(1);q[38]=CUR_PROCESS_HANDLE;
    Result rc=svcSendSyncRequest(c->h);
    return R_SUCCEEDED(rc)&&(q[1]==R51_OK||q[1]==0);
}
static u32 r52_hash(const u8 *src,const r51_case *s){
    u32 h=2166136261u;
    for(unsigned y=0;y<s->h;y++){
        const u16 *row=(const u16*)src+y*s->pitch;
        for(unsigned x=0;x<s->w;x++)h=(h^row[x])*16777619u;
    }
    return h;
}
/* Current spare is outside the registered set. Validate its contents after
 * subsequent decoder calls, before offering that exact allocation back to PP. */
static int r52_stable(r51_ctx *c,const r51_case *s){
    if(!c->swaps)return 1;
    u64 t=svcGetSystemTick();
    u8 *b=c->out[c->spare];
    if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)b,c->bytes)))return 0;
    if(r52_hash(b,s)!=c->detached_hash){
        app_log("r52 detached source changed id=%u spare=%u",c->detached_id,c->spare);return 0;
    }
    c->stable++;c->ownership+=svcGetSystemTick()-t;return 1;
}
static unsigned r52_morton(unsigned x,unsigned y){
    return (x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);
}
static int r52_gpu(r51_ctx *c,const r51_case *s,const u8 *src,u32 hash){
    /* Native pitch, direct transfer into a tiled texture-compatible allocation.
     * Sync API fences source lifetime. Verify each transferred visible picture
     * by walking the PICA200 Morton layout. No CPU picture copy. */
    u64 t=svcGetSystemTick();
    C3D_SyncDisplayTransfer((u32*)src,GX_BUFFER_DIM(s->pitch,s->h),
       (u32*)c->gpu,GX_BUFFER_DIM(s->pitch,s->h),
       GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(1)|
       GX_TRANSFER_RAW_COPY(0)|GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB565)|
       GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB565)|GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
    c->transfer+=svcGetSystemTick()-t;
    t=svcGetSystemTick();
    if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)c->gpu,c->bytes)))return 0;
    u32 h=2166136261u;
    const u16 *dst=(const u16*)c->gpu;
    for(unsigned y=0;y<s->h;y++)for(unsigned x=0;x<s->w;x++){
        unsigned off=((y/8)*(s->pitch/8)+x/8)*64+r52_morton(x%8,y%8);
        h=(h^dst[off])*16777619u;
    }
    for(unsigned j=c->payload;j<c->bytes;j++)if(c->gpu[j]!=0xa5)return 0;
    c->ownership+=svcGetSystemTick()-t;
    if(h!=hash){app_log("r52 transfer hash mismatch expected=%08lx got=%08lx",hash,h);return 0;}
    c->gpu_ok++;return 1;
}
static int r83_active;
static LightLock r88_guard;
static int r83_detach(r51_ctx*,unsigned,unsigned,u8*);
#include <libavutil/crc.h>
enum {R114_OBS_SLOTS=18,R114_OBS_FEEDS=100};
static struct r114_observation {
    unsigned offset,crc,pix,changed_at,changed_count,valid,unique;
    u64 tick;
    u8 *snapshot;
} r114_obs[R114_OBS_SLOTS];
static unsigned r114_obs_n,r114_obs_matches,r114_obs_early,r114_obs_unknown,r114_obs_mismatch;
static u64 r114_scan_ticks;
static unsigned r114_exact,r114_unique,r114_ambiguous,r114_observe_n;
static struct {unsigned serial,off,changed,count,pop,match,exact,unique,crc,pix;u64 observed,popped;} r114_observe[R114_OBS_FEEDS];

static int r114_hash(r51_ctx *c,unsigned off,unsigned *mv,unsigned *pix){
    const unsigned bytes=8160u*64;
    if(c->worksize<R63_BYTES+bytes||off>c->worksize-R63_BYTES-bytes)return 0;
    u8 *p=c->work+off;
    if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)(p+R63_BYTES),bytes)))return 0;
    *mv=av_crc(av_crc_get_table(AV_CRC_32_IEEE_LE),0,p+R63_BYTES,bytes);
    if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)p,R63_BYTES)))return 0;
    unsigned h=2166136261u;
    for(unsigned i=0;i<32;i++)for(unsigned j=0;j<16;j++)h=(h^p[i*(R63_Y/32)+j])*16777619u;
    *pix=h;return 1;
}
static void r114_scan_after_decode(r51_ctx *c,unsigned serial){
    if(!r114_scan||c->submitted>R114_OBS_FEEDS)return;
    u64 t=svcGetSystemTick();unsigned changed=0,last=0;
    for(unsigned i=0;i<r114_obs_n;i++){
        struct r114_observation *o=&r114_obs[i];unsigned mv,pix;
        if(!r114_hash(c,o->offset,&mv,&pix)){o->valid=0;continue;}
        if(!o->valid||mv!=o->crc||pix!=o->pix){
            o->changed_at=serial;o->changed_count=c->submitted;o->tick=svcGetSystemTick();o->unique=0;
            changed++;last=i;
            if(!o->snapshot)o->snapshot=malloc(8160u*64);
            if(o->snapshot)memcpy(o->snapshot,c->work+o->offset+R63_BYTES,8160u*64);
        }
        o->crc=mv;o->pix=pix;o->valid=1;
    }
    if(changed==1)r114_obs[last].unique=1;
    r114_scan_ticks+=svcGetSystemTick()-t;
}
static void r114_observe_pop(r51_ctx *c,unsigned serial,unsigned bus){
    if(!r114_scan||c->submitted>R114_OBS_FEEDS)return;
    u32 base=osConvertVirtToPhys(c->work);
    if(bus<base)return;
    unsigned off=bus-base,mv,pix;
    if(!r114_hash(c,off,&mv,&pix))return;
    unsigned i=0;while(i<r114_obs_n&&r114_obs[i].offset!=off)i++;
    if(i==r114_obs_n){
        if(i==R114_OBS_SLOTS)return;
        r114_obs_n++;
        r114_obs[i]=(struct r114_observation){.offset=off,.crc=mv,.pix=pix};
        r114_obs_unknown++;
        return;
    }
    struct r114_observation *o=&r114_obs[i];
    int match=o->valid&&o->crc==mv&&o->pix==pix;
    if(match){r114_obs_matches++;if(o->changed_at==serial&&c->submitted>o->changed_count)r114_obs_early++;}
    else if(o->valid)r114_obs_mismatch++;else r114_obs_unknown++;
    unsigned exact=match&&o->snapshot&&!memcmp(o->snapshot,c->work+off+R63_BYTES,8160u*64);
    unsigned early=exact&&o->changed_at==serial&&c->submitted>o->changed_count;
    if(early){r114_exact++;if(o->unique)r114_unique++;else r114_ambiguous++;}
    if(r114_observe_n<R114_OBS_FEEDS){
        unsigned n=r114_observe_n++;
        r114_observe[n].serial=serial;r114_observe[n].off=off;r114_observe[n].changed=o->changed_at;
        r114_observe[n].count=o->changed_count;r114_observe[n].pop=c->submitted;
        r114_observe[n].match=match;r114_observe[n].exact=exact;r114_observe[n].unique=o->unique;
        r114_observe[n].crc=mv;r114_observe[n].pix=pix;r114_observe[n].observed=o->tick;
        r114_observe[n].popped=svcGetSystemTick();
    }
    /* Match alone is not identity: identical frames / slot reuse remain ambiguous. */
}
static double r114_rel(u64 tick){return tick&&tick>=r114_epoch?r51_ms(tick-r114_epoch):-1.0;}
static void r114_report(void){
    if(!r114_trace)return;
    unsigned refs=0,delayed=0,more=0,requests=0,firstn=0,firstzero=0;
    u64 service=0,reorder=0,copy=0,wait=0;
    for(unsigned i=0;i<R114_LIMIT;i++){
        struct r114_row *a=&r114_rows[i];
        if(a->submit&&a->decode&&a->pop&&a->pub&&a->pop>=a->decode&&a->pub>=a->pop){
            refs++;service+=a->decode-a->submit;reorder+=a->pop-a->decode;copy+=a->pub-a->pop;
            unsigned d=a->pop_count-a->dec_count;delayed+=!!d;more+=d;
        }
        if(a->request&&a->ready){requests++;wait+=a->ready-a->request;}
        if(a->first_mb){firstn++;firstzero+=a->first_mb==1;}

    }
    app_log("r114 summary refs=%u delayed=%u additional=%u submit_decode_ms=%.3f decode_pop_ms=%.3f pop_pub_ms=%.3f requests=%u request_wait_ms=%.3f first_direct=%u first_mb0=%u",
        refs,delayed,more,r51_ms(service),r51_ms(reorder),r51_ms(copy),requests,r51_ms(wait),firstn,firstzero);
    if(r114_scan)app_log("r114 scan slots=%u matches=%u early_candidate=%u unknown=%u mismatch=%u scan_ms=%.3f exact=%u unique=%u ambiguous=%u",
        r114_obs_n,r114_obs_matches,r114_obs_early,r114_obs_unknown,r114_obs_mismatch,r51_ms(r114_scan_ticks),r114_exact,r114_unique,r114_ambiguous);
    for(unsigned i=0;i<r114_obs_n;i++){free(r114_obs[i].snapshot);r114_obs[i].snapshot=NULL;}
}
static void r114_dump(unsigned run){
    char path[128];snprintf(path,sizeof path,DIR "/r114b-life-%u.csv",run);
    FILE *f=fopen(path,"w");if(!f){app_log("r114 trace save failed run=%u",run);return;}
    fprintf(f,"serial,flags,poc,frame_num,pts,submit,ipc,decode,pop,pub,dec_count,pop_count,offset,ref,cpu,request,ready,geom,first_mb,commit_ms,deadline_ms,deadline_valid");
    for(unsigned j=0;j<16;j++)fprintf(f,",q%u",j);
    fputc('\n',f);
    for(unsigned i=0;i<R114_LIMIT;i++){
        struct r114_row *a=&r114_rows[i];if(!a->flags)continue;
        fprintf(f,"%u,%u,%d,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%u,%u,%u,%u,%.3f,%.3f,%.3f,%.3f,%d,%u,%u,%u",
            i+1,a->flags,a->poc,a->frame_num,a->pts,r114_rel(a->submit),r51_ms(a->ipc),r114_rel(a->decode),r114_rel(a->pop),r114_rel(a->pub),
            a->dec_count,a->pop_count,a->offset,a->ref,r114_rel(a->cpu),r114_rel(a->request),r114_rel(a->ready),r114_rel(a->geom),
            (int)a->first_mb-1,a->commit_ms,a->deadline,a->deadline_valid);
        for(unsigned j=0;j<16;j++)fprintf(f,",%08lx",(unsigned long)a->decode_words[j]);
        fputc('\n',f);
    }
    int error=ferror(f);if(fclose(f))error=1;
    if(r114_scan){
        snprintf(path,sizeof path,DIR "/r114b-observe-%u.csv",run);f=fopen(path,"w");
        if(f){
            fprintf(f,"serial,offset,changed_serial,changed_count,pop_count,hash_match,exact,unique,crc,pix,observed_ms,popped_ms\n");
            for(unsigned j=0;j<r114_observe_n;j++)fprintf(f,"%u,%u,%u,%u,%u,%u,%u,%u,%08lx,%08lx,%.3f,%.3f\n",
                r114_observe[j].serial,r114_observe[j].off,r114_observe[j].changed,r114_observe[j].count,r114_observe[j].pop,
                r114_observe[j].match,r114_observe[j].exact,r114_observe[j].unique,(unsigned long)r114_observe[j].crc,(unsigned long)r114_observe[j].pix,
                r114_rel(r114_observe[j].observed),r114_rel(r114_observe[j].popped));
            if(ferror(f))error=1;if(fclose(f))error=1;
        }else error=1;
    }
    app_log("r114 trace saved run=%u ok=%d",run,!error);
}
#include "mvd_r115.h"
#include "mvd_r117.h"
#ifdef ANI_G1_LIVE
/* The backend copies one completed native surface. Consumers finish reading
 * it synchronously (reference metadata is copied by r71_capture and pixels
 * are extracted by r117_raw). No backend address is accepted from IPC. */
static int r51_independent_pop(r51_ctx*c,const r51_case*s,int end){
    if(s->w||s->standalone||!s->tiles)return 0;
    if(end&&!g1l_drain(&c->independent))return R120_MVD(c,180,-1,~0u,0);
    for(unsigned k=0;k<20;k++){
        g1l_picture p={0};u64 t=svcGetSystemTick();
        int rc=g1l_pop(&c->independent,c->work,G1L_FRAME_BYTES,&p);
        c->pop+=svcGetSystemTick()-t;
        if(!rc){
            if(end&&c->frames!=c->submitted)return R120_MVD(c,180,-1,~0u,0);
            return 1;
        }
        int slot=rc>0?r93_slot_for_pts(p.serial):-1;
        if(rc<0||slot<0||slot>=R51_N||c->seen[slot]||r71_targets[slot])
            return R120_MVD(c,slot<0?180:(unsigned)slot,-1,~0u,0);
        unsigned id=(unsigned)slot;u32 bus=osConvertVirtToPhys(c->work);
        c->layouts[1]++;
        r156_row*tr=r156_at(r90_stream?r93_serial[id]:0);
        if(tr)tr->mvd_pop=r156_stamp();
        if(r113_test&&r90_stream)r113_time[id].pop=svcGetSystemTick();
        if(r71_active){
            u64 ct=svcGetSystemTick();LightLock_Lock(&r88_guard);
            int captured=r71_capture(c->work,c->worksize,bus,id,1);
            LightLock_Unlock(&r88_guard);
            if(r116_mode)r116_cost[8]+=svcGetSystemTick()-ct;
            if(!captured)return R120_MVD(c,id,-1,~0u,0);
        }
        if(tr)tr->mvd_capture_end=r156_stamp();
        if(r117_mode>=2&&!r117_raw(c,id,1,bus))return R120_MVD(c,id,-1,~0u,0);
        if(r63_mode&&!r63_raw(c->work,c->worksize,bus,id,1,c->submitted))return R120_MVD(c,id,-1,~0u,0);
        c->seen[id]=1;c->frames++;
    }
    return R120_MVD(c,180,-1,~0u,0);
}
#endif
static int r51_pop(r51_ctx *c,const r51_case *s,int end){
#ifdef ANI_G1_LIVE
    if(c->independent.active)return r51_independent_pop(c,s,end);
#endif
    for(int k=0;k<20;k++){
        u32 r=r51_ipc(c,0x90042,end,0,0,0,0,&c->pop);
        if(r==R51_OK)return 1;
        int slot=r93_slot_for_pts(c->q[10]);
        if(r!=R51_PIC||((c->q[0]>>6)&63)<17||slot<0||
           c->seen[slot]||c->q[12]||c->q[13]||c->q[14]){
            app_log("r51 pop rejected rc=%08lx id=%lu damage=%lu",r,c->q[10],c->q[12]);return R120_MVD(c,slot<0?180:(unsigned)slot,r,~0u,0);
        }
        r115_pop_record(c,c->q[10]);
        unsigned id=slot,layout=c->q[17]&255;
        if(layout>1)return R120_MVD(c,id,-1,~0u,0);
        c->layouts[layout]++;
        r156_row *tr=r156_at(r90_stream?r93_serial[id]:0);if(tr)tr->mvd_pop=r156_stamp();
        if(r113_test&&r90_stream)r113_time[id].pop=svcGetSystemTick();
        struct r114_row *trace=r114_record(r90_stream?r93_serial[id]:0);
        if(trace){trace->pop=svcGetSystemTick();trace->pop_count=c->submitted;
            u32 base=osConvertVirtToPhys(c->work);trace->offset=c->q[9]>=base?c->q[9]-base:~0u;}
        if(r90_stream&&!r71_disposable[id])r114_observe_pop(c,r93_serial[id],c->q[9]);
        if(r71_active){
            u64 ct=svcGetSystemTick();
            if(r90_stream)LightLock_Lock(&r88_guard);
            int captured=r115_capture_or_verify(c,id,layout);
            if(r90_stream)LightLock_Unlock(&r88_guard);
            if(r116_mode)r116_cost[8]+=svcGetSystemTick()-ct;
            if(!captured)return R120_MVD(c,id,-1,~0u,0);
        }
        if(r75_capture_on&&!r71_disposable[id]&&r73_needed[id]&&!r71_capture(c->work,c->worksize,c->q[9],id,layout))return R120_MVD(c,id,-1,~0u,0);
        if(tr)tr->mvd_capture_end=r156_stamp();
        if(s->standalone){
            /* The raw tiled DPB surface stays MVD-owned. Use it only during
             * this synchronous callback and verify its complete Y/UV extent. */
            u32 base=osConvertVirtToPhys(c->work),bus=c->q[9];
            const unsigned ybytes=1920u*1088u;
            if(layout!=1||bus<base||bus-base>c->worksize-ybytes*3/2||(bus&7)){
                app_log("r62 invalid tiled source");return R120_MVD(c,id,-1,~0u,0);
            }
            if(s->standalone==2&&id%5==4)c->omitted++;
            else{
                c->cfg.physaddr_colorconv_indata=bus;
                c->cfg.physaddr_colorconv_unk0=bus+ybytes;
                /* One output buffer only; no multibuffer registration or
                 * attached PP state. Keep the known cache-safe RGB565 format. */
                u64 t=svcGetSystemTick();
                r=R51_CMD(0x1e0044,sizeof(c->cfg));
                c->pp_config+=svcGetSystemTick()-t;
                if(r!=R51_OK&&r!=0){app_log("r62 standalone config rc=%08lx id=%u",r,id);return R120_MVD(c,id,-1,~0u,0);}
                r=r51_ipc(c,0x1a0000,0,0,0,0,0,&c->pp_run);
                if(r!=R51_OK&&r!=0){app_log("r62 standalone PP rc=%08lx id=%u",r,id);return R120_MVD(c,id,-1,~0u,0);}
                t=svcGetSystemTick();
                if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)c->out[0],c->bytes)))return R120_MVD(c,id,-1,~0u,0);
                for(unsigned j=c->payload;j<c->bytes;j++)
                    if(c->out[0][j]!=0xa5){app_log("r62 output guard damaged");return R120_MVD(c,id,-1,~0u,0);}
                if(!r115_raw)c->hash[id]=r52_hash(c->out[0],s);
                c->copy+=svcGetSystemTick()-t;c->converted++;
            }
        }else if(s->w){
            if(r115_raw&&r115_single){c->seen[id]=1;c->frames++;continue;}
            r=r51_ipc(c,0x200002,0,0,0,0,0,&c->select);
            if(R_FAILED(r)||((c->q[0]>>6)&63)<3)return R120_MVD(c,id,r,~0u,0);
            u8 *src=NULL;unsigned selected=11;
            for(unsigned i=0;i<((s->swap||r83_active)?11u:10u);i++)
                if(c->q[2]==r51_va(c->out[i])||c->q[2]==(u32)c->out[i]){src=c->out[i];selected=i;}
            if(!src){app_log("r51 unknown selected buffer");return R120_MVD(c,id,-1,~0u,0);}
            if(r83_active){if(!r83_detach(c,id,selected,src))return R120_MVD(c,id,-1,selected,0);}
            else if(r81_live&&!r81_upload(id,src,s->pitch))return R120_MVD(c,id,-1,~0u,0);
            if(r75_capture_on&&!r75_capture_pic(id,src,s->pitch))return R120_MVD(c,id,-1,~0u,0);
            if(s->swap){
                if(selected==c->spare){app_log("r52 selected detached spare index=%u",selected);return R120_MVD(c,id,-1,~0u,0);}
                if(!r52_stable(c,s))return R120_MVD(c,id,-1,~0u,0);
                u32 current=c->q[2],chroma=c->q[3];
                if(chroma!=0){app_log("r52 unexpected chroma VA");return R120_MVD(c,id,-1,~0u,0);}
                /* Only original registered addresses and one fixed extra
                 * mapping, never a new address after first override. */
                u32 r=r51_ipc(c,0x00210100,current,0,r51_va(c->out[c->spare]),0,0,&c->exchange);
                if(r!=R51_OK&&r!=0){app_log("r52 override rejected %08lx",r);return R120_MVD(c,id,-1,~0u,0);}
                c->spare=selected;c->detached_id=id;c->swaps++;
            }
            /* No output copies. Hash only visible pixels for stride oracle.
             * Full allocated extent explicitly invalidated; the firmware wrapper
             * calculates its own cache length from unpadded dimensions. */
            u64 t=svcGetSystemTick();
            if(r71_nohash){
                if(r117_quality&&!r117_quality_n&&id==0&&s->w==800&&
                    R_SUCCEEDED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,c->payload)))
                    r117_quality_copy(src,s->pitch,id);
                c->seen[id]=1;c->frames++;continue;
            }
            if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,c->bytes)))return R120_MVD(c,id,-1,~0u,0);
            for(unsigned j=c->payload;j<c->bytes;j++)
                if(src[j]!=0xa5){app_log("r51 output guard modified id=%u offset=%u",id,j);return R120_MVD(c,id,-1,~0u,0);}
            u32 h=r52_hash(src,s);
            c->hash[id]=h;c->copy+=svcGetSystemTick()-t;
            if(s->swap){
                c->detached_hash=h;
                if(!r52_gpu(c,s,src,h))return R120_MVD(c,id,-1,~0u,0);
            }
        }else{
            u32 base=osConvertVirtToPhys(c->work),bus=c->q[9];
            if(bus<base||bus-base>c->worksize-3133440u){
                app_log("r51 raw address out of work bounds");return R120_MVD(c,id,-1,~0u,0);
            }
            if(r117_mode>=2&&!r117_raw(c,id,layout,bus))return R120_MVD(c,id,-1,~0u,0);
            if(r63_mode&&!r63_raw(c->work,c->worksize,bus,id,layout,c->submitted))return R120_MVD(c,id,-1,~0u,0);
        }
        c->seen[id]=1;c->frames++;
    }
    return R120_MVD(c,180,-1,~0u,0);
}
static int r51_feed(r51_ctx *c,const r51_case *s,const r51_packet *p,unsigned id){
    unsigned limit=r90_stream&&vp_r101_warm&&c->frames?HY88_WARM_MAX:R51_CAP;
    u32 n=p->n;
    if(!n||n>limit){app_log("r101 MVD submit rejected serial=%u bytes=%u limit=%u frames=%u",id,n,limit,c->frames);return R120_MVD(c,r93_slot_for_pts(id),-1,~0u,0);}
    if(n>R51_CAP)app_log("r101 MVD warm submit serial=%u bytes=%u prior_frames=%u",id,n,c->frames);
    struct r115_entry *early=r115_row(id);if(early)early->submit=svcGetSystemTick();
    struct r114_row *trace=r114_record(r90_stream?id+1:0);
    if(trace)trace->submit=svcGetSystemTick();
    r156_row *tr=r156_at(r90_stream?id+1:0);if(tr)tr->mvd_begin=r156_stamp();
#ifdef ANI_G1_LIVE
    if(c->independent.active){
        u64 t=svcGetSystemTick();
        int ok=g1l_submit(&c->independent,p->data,n,id);
        u64 dt=svcGetSystemTick()-t;
        c->calls++;c->decode+=dt;
        if(!ok)return R120_MVD(c,r93_slot_for_pts(id),-1,~0u,0);
        c->submitted++;c->counts[p->type]++;c->times[p->type]+=dt;
        if(dt>c->max[p->type])c->max[p->type]=dt;
        if(trace){trace->decode=svcGetSystemTick();trace->dec_count=c->submitted;trace->ipc=dt;}
        if(tr){tr->mvd_decode=r156_stamp();tr->mvd_ipc=r156_delta(dt);}
        return r51_independent_pop(c,s,0);
    }
#endif
    memcpy(c->input,p->data,n);memset(c->input+n,0,64);
    u64 dt=0;unsigned decoded=0;
    for(unsigned k=0;k<128;k++){
        {Result e=GSPGPU_FlushDataCache(c->input,n+64);if(R_FAILED(e))return R120_MVD(c,r93_slot_for_pts(id),e,~0u,0);}
        u32 r=r51_ipc(c,0x80142,r51_va(c->input),osConvertVirtToPhys(c->input),n,id,0,&dt);
        u32 left=c->q[4];c->calls++;
        if(r==R51_HDR){
            if(R51_CMD(0xa0000,0)!=R51_OK||c->q[2]!=1920||c->q[3]!=1088||c->q[14])return R120_MVD(c,r93_slot_for_pts(id),-1,~0u,0);
            app_log("r51 header layout=%08lx",c->q[10]);
        }else if(r==0x17003)decoded++;
        else if(r!=0x17001&&r!=R51_OK){app_log("r51 decode rejected id=%u rc=%08lx",id,r);return R120_MVD(c,r93_slot_for_pts(id),r,~0u,0);}
        if(left>n||(left==n&&r!=R51_HDR))return R120_MVD(c,r93_slot_for_pts(id),-1,~0u,0);
        if(left&&left<n){
            size_t next=annexb_mvd_resume(c->input,n,left);
            if(next==n){if(!annexb_mvd_zero_tail(c->input,n,left))return R120_MVD(c,r93_slot_for_pts(id),-1,~0u,0);left=0;}
            else{n-=next;memmove(c->input,c->input+next,n);memset(c->input+n,0,64);continue;}
        }
        if(left)continue;
        if(decoded!=1){app_log("r51 picture count in AU %u is %u",id,decoded);return R120_MVD(c,r93_slot_for_pts(id),-1,~0u,0);}
        c->submitted++;c->counts[p->type]++;c->times[p->type]+=dt;c->decode+=dt;
        if(dt>c->max[p->type])c->max[p->type]=dt;
        if(trace){trace->decode=svcGetSystemTick();trace->dec_count=c->submitted;trace->ipc=dt;memcpy(trace->decode_words,c->q,sizeof trace->decode_words);}
        if(tr){tr->mvd_decode=r156_stamp();tr->mvd_ipc=r156_delta(dt);}
        r115_after(c,id,dt);
        if(r90_stream)r114_scan_after_decode(c,id+1);
        return r51_pop(c,s,0);
    }
    return R120_MVD(c,r93_slot_for_pts(id),-1,~0u,0);
}
#include "mvd_r83.h"
static int r51_run(const r51_case *s,const r51_packet *pack,u32 *hashes){
    r51_ctx *c=calloc(1,sizeof *c);if(!c)return 0;
    int pass=0,cleanup=1,c3d=0;u64 start=0;c->spare=10;
    /* Same compact allocation as r50's five-reference SW5 + multibuffer.
     * Raw runs retain the same allocation to control memory conditions. */
    c->worksize=(448u*8160+32)*(r88_count?r88_refs+1:6)+0x2000+448u*8160+4096;
    if(r115_raw&&r115_reorder)c->worksize=(448u*8160+32)*17+0x2000+448u*8160+4096;
#ifdef ANI_G1_LIVE
    const int independent=r90_stream;
    if(independent){
        if(!s->tiles||s->w||s->standalone||!r117_live){
            app_log("independent G1 requires native hybrid mode");goto finish;
        }
        c->worksize=G1L_FRAME_BYTES+4096;
    }
#endif
    c->payload=s->pitch*s->h*2;c->bytes=c->payload+4096+(r86_pad?1024*8*2:0);
    app_log("r51 start %s tiles=%u w=%u h=%u pitch=%u free=%lu",s->name,s->tiles,s->w,s->h,s->pitch,(u32)linearSpaceFree());
    unsigned input_cap=r90_stream&&vp_r101_warm?HY88_WARM_MAX:R51_CAP;
    if(linearSpaceFree()<c->worksize+input_cap+64+(s->w?(s->swap?12u:r83_active?11u:10u)*c->bytes:0)+1024*1024)goto finish;
    c->work=linearAlloc(c->worksize);c->input=linearAlloc(input_cap+64);
    if(!c->work||!c->input)goto finish;
    memset(c->work,0,c->worksize);GSPGPU_FlushDataCache(c->work,c->worksize);
    if(s->w)for(unsigned i=0;i<((s->swap||r83_active)?11u:10u);i++){
        c->out[i]=linearAlloc(c->bytes);if(!c->out[i])goto finish;
        memset(c->out[i],0xa5,c->bytes);GSPGPU_FlushDataCache(c->out[i],c->bytes);
    }
    if(s->swap){
        c->gpu=linearAlloc(c->bytes);if(!c->gpu)goto finish;
        memset(c->gpu,0xa5,c->bytes);GSPGPU_FlushDataCache(c->gpu,c->bytes);
        c3d=C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);if(!c3d)goto finish;
    }
#ifdef ANI_G1_LIVE
    if(independent){
        if(!g1l_open(&c->independent)){app_log("independent G1 live v1 provider unavailable; no Nintendo fallback");goto finish;}
        r115_peek=0;r114_scan=0;r114_defer=0;
        app_log("independent G1 live v1: native tiled hardware + hybrid CPU");
    }else
#endif
    {
    if(R_FAILED(srvGetServiceHandle(&c->h,"mvd:STD")))goto finish;
    if(r51_ipc(c,0x10082,r51_va(c->work),c->worksize,0,0,0,NULL)!=0)goto finish;
    c->init=1;
    if(r51_ipc(c,0x50100,!(r115_raw&&r115_reorder),0,0,s->tiles,0,NULL)!=R51_OK)goto finish;
    c->dec=1;
    if(s->w){
        if(R51_CMD(0x180000,0)!=R51_OK)goto finish;
        c->pp=1;
        if(!s->standalone){
            if(R51_CMD(0x1b0040,1)!=R51_OK)goto finish;
            c->link=1;
        }
        c->cfg.input_type=s->standalone?(MVDSTD_InputFormat)0x020002:MVD_INPUT_H264;c->cfg.inwidth=1920;c->cfg.inheight=1088;
        c->cfg.output_type=MVD_OUTPUT_BGR565;c->cfg.outwidth=s->w;c->cfg.outheight=s->h;
        c->cfg.physaddr_outdata0=osConvertVirtToPhys(c->out[0]);
        c->cfg.unk_x6c[0]=1;u32 colors[]={298,409,208,100,516};
        memcpy(&c->cfg.unk_x6c[6],colors,sizeof colors);c->cfg.unk_x6c[15]=1;
        if(s->pitch!=s->w){c->cfg.flag_x104=1;c->cfg.output_width_override=s->pitch;c->cfg.output_height_override=s->h;}
        if(!s->standalone){
            u32 r=R51_CMD(0x1e0044,sizeof(c->cfg));
            if(r!=R51_OK){app_log("r51 PP config rejected %08lx",r);goto finish;}
            if(!(r115_raw&&r115_single)&&!r51_register(c)){app_log("r51 buffer registration rejected");goto finish;}
        }
    }
    }
    if(!r117_init())goto finish;
    start=svcGetSystemTick();r115_reset();
    if(r114_trace&&r90_stream){
        r114_epoch=start;memset(r114_rows,0,sizeof r114_rows);
        memset(r114_obs,0,sizeof r114_obs);
        r114_obs_n=r114_obs_matches=r114_obs_early=r114_obs_unknown=r114_obs_mismatch=0;r114_scan_ticks=0;
        r114_exact=r114_unique=r114_ambiguous=r114_observe_n=0;
    }
    if(r69_concurrent){
        r69_worker_ok=0;r69_worker_done=0;
        r69_thread=threadCreate(r69_worker,NULL,128*1024,0x30,2,false);
        if(!r69_thread){app_log("r69 core2 thread creation refused");goto finish;}
    }
    if(r118_active){
        memset(r118_rows,0,sizeof r118_rows);
        memset(r118c_rows,0,sizeof r118c_rows);
        r81_geometry_copy=r81_producer_wait=0;
        r118_copy_checks=r118_copy_bad=r118_copy_fast=r118_copy_fallback=0;
    }
    if(r71_active){
        r71_frontier=r71_abort=r71_cpu_ready=0;r71_wait_ticks=r71_capture_ticks=0;r71_capture_count=0;
        r73_live_count=r73_peak=0;
        memset(r71_captured,0,sizeof r71_captured);
        LightEvent_Init(&r71_event,RESET_ONESHOT);
        r71_thread=threadCreate(r71_worker,NULL,128*1024,0x30,2,false);
        if(!r71_thread){app_log("r71 core2 thread creation refused");goto finish;}
    }
    unsigned limit=r73_n?r73_n:(r63_mode||r69_limit||r71_active)?R63_N:R51_N;
    if(r90_stream){
        if(!r90_play(c,s))goto finish;
        limit=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE);
    }else if(r88_count){
        if(!r88_play(c,s,pack))goto finish;
    }else if(r83_active){
        if(!r83_play(c,s,pack,start))goto finish;
    }else{
        for(unsigned i=0;i<limit;i++){
            hidScanInput();if((hidKeysDown()&KEY_B)||!aptMainLoop())goto finish;
            if(r71_active&&__atomic_load_n(&r71_abort,__ATOMIC_ACQUIRE))goto finish;
            if(r81_live&&!r81_drain(0))goto finish;
            if(!(r71_active&&r71_targets[i])){
                if(!r51_feed(c,s,&pack[i],i))goto finish;
            }
            if(r71_active){
                __atomic_store_n(&r71_frontier,i+1,__ATOMIC_RELEASE);
                LightEvent_Signal(&r71_event);
            }
        }
        if(!r51_pop(c,s,1))goto finish;
        if(r81_live){
            if(!r81_drain(1))goto finish;
            r81_fence();
        }
    }
    if(!r117_drain())goto finish;
    c->wall=svcGetSystemTick()-start;
    unsigned expected=limit-(r71_active?r71_count:0);
    pass=c->frames==expected&&c->submitted==expected;
    if(r71_active){
        if(!r90_stream)for(unsigned i=0;i<limit;i++)if(c->seen[i]==r71_targets[i])pass=0;
        if(r71_capture_count+(r90_stream&&r96_selective?r96_meta_skipped:0)!=(r90_stream?r73_refs:r73_mode==2?r73_need_count:23))pass=0;
    }
    if(s->standalone)pass=pass&&c->converted+c->omitted==R51_N&&c->converted==(s->standalone==2?144:180);
    if(s->swap)pass=pass&&c->swaps==R51_N&&c->gpu_ok==R51_N&&r52_stable(c,s)&&c->stable==R51_N;
finish:
    if(r81_live)r81_fence();
    if(r71_thread){
        u64 end=svcGetSystemTick();
        if(!pass){R120_FAULT("mvd-session",180,-1);__atomic_store_n(&r71_abort,1,__ATOMIC_RELEASE);LightEvent_Signal(&r71_event);}
        if(threadJoin(r71_thread,10000000000ULL)!=0){
            app_log("r71 worker timeout; terminate to avoid unsafe lifetime");svcExitProcess();
        }
        threadFree(r71_thread);r71_thread=NULL;
        pass=pass&&r69_worker_ok&&(r71_capture_count+(r90_stream&&r96_selective?r96_meta_skipped:0)==(r90_stream?r73_refs:r73_mode==2?r73_need_count:23));
        u64 combined=end>r69_cpu_end?end:r69_cpu_end;
        if(r73_mode==2)app_log("r73 result n=%u schedule=%u targets=%d verify=%d pass=%d needed=%u peak=%u capture_ms=%.3f mvd_ms=%.3f cpu_wait_ms=%.3f combined_ms=%.3f",
            r73_n,r73_schedule,r71_count,r71_verify,pass,r73_need_count,r73_peak,r51_ms(r71_capture_ticks),
            r51_ms(end-start),r51_ms(r71_wait_ticks),r51_ms(combined-start));
        app_log("r71 split count=%d verify=%d pass=%d mvd=%u captured=%u capture_ms=%.3f mvd_wall_ms=%.3f combined_wall_ms=%.3f",
            r71_count,r71_verify,pass,c->frames,r71_capture_count,r51_ms(r71_capture_ticks),
            r51_ms(end-start),r51_ms(combined-start));
    }
    if(r69_thread){
        u64 end=svcGetSystemTick();
        if(threadJoin(r69_thread,10000000000ULL)!=0){
            app_log("r69 CPU worker timeout; terminate to avoid unsafe lifetime");svcExitProcess();
        }
        threadFree(r69_thread);r69_thread=NULL;
        u64 a=start>r69_cpu_start?start:r69_cpu_start;
        u64 b=end<r69_cpu_end?end:r69_cpu_end;
        app_log("r69 overlap pass=%d overlap_ms=%.3f mvd_wall_ms=%.3f combined_wall_ms=%.3f",
            r69_worker_ok,b>a?r51_ms(b-a):0,r51_ms(end-start),
            r51_ms((end>r69_cpu_end?end:r69_cpu_end)-start));
        pass=pass&&r69_worker_ok;
    }
    if(r90_stream)r114_report();
    if(c->link&&R_FAILED(R51_CMD(0x1c0000,0)))cleanup=0;
    if(c->pp&&R_FAILED(R51_CMD(0x190000,0)))cleanup=0;
    if(c->dec&&R_FAILED(R51_CMD(0x70000,0)))cleanup=0;
    if(c->init&&R_FAILED(R51_CMD(0x20000,0)))cleanup=0;
    if(c->h)svcCloseHandle(c->h);
#ifdef ANI_G1_LIVE
    if(c->independent.active){
        app_log("independent G1 hardware submitted=%u returned=%u",c->independent.submitted,c->independent.returned);
        if(!g1l_close(&c->independent))cleanup=0;
    }
#endif
    if(!cleanup){app_log("r51 cleanup failure, terminate rather than reuse buffers");svcExitProcess();}
    if(r117_mode>=2){r117_report();r117_stop();}
    if(c->work)linearFree(c->work);
    if(c->input)linearFree(c->input);
    if(c3d){C3D_FrameSync();C3D_Fini();}
    if(c->gpu)linearFree(c->gpu);
    for(unsigned i=0;i<11;i++)if(c->out[i])linearFree(c->out[i]);
    if(s->standalone)app_log("r62 selective %s pass=%d converted=%u omitted=%u config_ms=%.3f standalone_ms=%.3f",
        s->name,pass,c->converted,c->omitted,r51_ms(c->pp_config),r51_ms(c->pp_run));
    if(s->swap)app_log("r52 swap %s pass=%d swaps=%u stable=%u gpu=%u exchange_ms=%.3f transfer_ms=%.3f oracle_ms=%.3f",
       s->name,pass,c->swaps,c->stable,c->gpu_ok,r51_ms(c->exchange),r51_ms(c->transfer),r51_ms(c->ownership));
    app_log("r51 result %s pass=%d submitted=%u frames=%u linear=%u tiled=%u calls=%u decode=%.3f pop=%.3f select=%.3f verify=%.3f wall=%.3f",
        s->name,pass,c->submitted,c->frames,c->layouts[0],c->layouts[1],c->calls,r51_ms(c->decode),r51_ms(c->pop),r51_ms(c->select),r51_ms(c->copy),r51_ms(c->wall));
    for(unsigned i=0;i<3;i++)app_log("r51 type %s %c count=%u mean=%.3f max=%.3f",s->name,"PBI"[i],c->counts[i],c->counts[i]?r51_ms(c->times[i])/c->counts[i]:0,r51_ms(c->max[i]));
    if(pass&&hashes)memcpy(hashes,c->hash,sizeof c->hash);
    free(c);return pass;
}
static void r51_suite(int exchange){
    FILE *f=fopen(exchange==23?DIR "/r117-matched.bin":DIR "/r51-packets.bin","rb");
    if(!f){app_log("r51 missing fixture");return;}
    fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
    unsigned char *data=n>8&&n<10*1024*1024?malloc(n):NULL;
    r51_packet p[R51_N];u32 count=0;size_t off=8;int valid=0;
    if(data&&fread(data,1,n,f)==(size_t)n&&!memcmp(data,"R51A",4)){
        memcpy(&count,data+4,4);
        if(count==R51_N){
            for(unsigned i=0;i<count;i++){
                u32 len,type;if(off+8>(size_t)n)break;
                memcpy(&len,data+off,4);memcpy(&type,data+off+4,4);off+=8;
                if(!len||len>R51_CAP||type>2||off+len>(size_t)n)break;
                p[i]=(r51_packet){data+off,len,type};off+=len;
                if(i==count-1&&off==(size_t)n)valid=1;
            }
        }
    }
    fclose(f);
    if(exchange==23&&valid){
        static const r51_case modes[]={{"r117c-combined",1,800,224,1024,0,0},{"r117c-native",1,0,0,0,0,0}};
        static const unsigned order[]={0,1,7,8,8,7,1,0};
        r71_nohash=r115_on=1;
        for(unsigned j=0;j<sizeof order/sizeof *order&&!aptShouldClose();j++){
            r117_mode=order[j];
            app_log("r117c start run=%u mode=%d",j,r117_mode);
            int ok=r51_run(&modes[r117_mode!=0],p,NULL);
            app_log("r117c end run=%u pass=%d",j,ok);r115_dump(j+400);
        }
        r117_mode=r71_nohash=r115_on=0;free(data);return;
    }
    if(exchange==22&&valid){
        static const r51_case modes[]={{"r117b-combined",1,800,224,1024,0,0},{"r117b-native",1,0,0,0,0,0}};
        static const unsigned order[]={0,1,6,7,7,6,1,0};
        r71_nohash=1;
        for(unsigned j=0;j<sizeof order/sizeof *order&&!aptShouldClose();j++){
            r117_mode=order[j];r117_quality=j==0||j==3;
            app_log("r117b start run=%u mode=%d",j,r117_mode);
            int ok=r51_run(&modes[r117_mode!=0],p,NULL);
            app_log("r117b end run=%u pass=%d",j,ok);r117_quality_dump(j);
        }
        r117_quality=r117_mode=r71_nohash=0;free(data);return;
    }
    if(exchange==21&&valid){
        static const r51_case modes[]={{"r117-combined",1,800,224,1024,0,0},{"r117-native",1,0,0,0,0,0}};
        static const unsigned order[]={0,1,2,3,4,5,5,4,3,2,1,0};
        r71_nohash=1;
        for(unsigned j=0;j<sizeof order/sizeof *order&&!aptShouldClose();j++){
            r117_mode=order[j];
            app_log("r117 start run=%u mode=%d",j,r117_mode);
            int ok=r51_run(&modes[r117_mode!=0],p,NULL);
            app_log("r117 end run=%u pass=%d",j,ok);
        }
        r117_mode=r71_nohash=0;free(data);return;
    }
    if(exchange==20&&valid){
        static const r51_case modes[]={
            {"r115-raw-tiled",1,0,0,0,0,0},{"r115-raw-linear",0,0,0,0,0},
            {"r115-combined",1,800,224,1024,0,0},{"r115-standalone",1,800,224,1024,0,1},
            {"r115-single",1,800,224,1024,0,0},{"r115-reorder",1,0,0,0,0,0}};
        static const unsigned order[]={2,0,1,3,4,5,5,4,3,1,0,2};
        r115_on=r115_raw=1;r71_nohash=1;
        for(unsigned j=0;j<sizeof order/sizeof *order&&!aptShouldClose();j++){
            unsigned k=order[j];r115_peek=1;r115_single=k==4;r115_reorder=k==5;
            r115_reset();
            app_log("r115 raw start run=%u mode=%u",j+20,k);
            int ok=r51_run(&modes[k],p,NULL);
            app_log("r115 raw end run=%u pass=%d",j+20,ok);r115_dump(j+20);
        }
        r115_on=r115_raw=r115_peek=r115_single=r115_reorder=r71_nohash=0;
        free(data);return;
    }
    if(exchange==15&&valid){
        u32 hash=2166136261u;
        for(long i=0;i<n;i++)hash=(hash^data[i])*16777619u;
        valid=hash==R83_FNV;
    }
    if(!valid){app_log("r51 invalid fixture");free(data);return;}
    static const r51_case cases[]={
        {"raw-tiled",1,0,0,0,0,0},{"raw-linear",0,0,0,0,0,0},
        {"pp-min",1,32,32,32,0,0},{"pp-fast400",1,416,240,416,0,0},
        {"pp-pow2",1,512,224,512,0,0},{"pp-fast800",1,800,224,800,0,0},
        {"pp-stride800",1,800,224,1024,0,0},{"raw-tiled-repeat",1,0,0,0,0,0}};
    if(exchange==14||exchange==15||exchange==16||exchange==17||exchange==18||exchange==19){
        r87_pad=exchange==19;
        r86_pad=exchange>=18;
        r85_diag=exchange==17;
        r84_suite=exchange>=16;
        r83_active=exchange==15||r84_suite;
        static const r51_case mode={"r81-live",1,800,224,1024,0,0};
        r73_n=180;r73_refs=0;int ok=1;
        memset(r73_col,255,sizeof r73_col);memset(r75_refs_for,0,sizeof r75_refs_for);
        for(unsigned i=0;i<180;i++){
            r63_data[i]=p[i].data;r63_len[i]=p[i].n;
            if(!r66_one_slice(p[i].data,p[i].n))ok=0;
            r71_disposable[i]=h264_disposable_access(p[i].data,p[i].n,0);
            r71_targets[i]=r71_disposable[i];r73_refs+=!r71_disposable[i];
        }
        r71_count=180-r73_refs;r75_mode=1;
        if(ok)ok=r73_plan();
        r75_mode=0;
        int graphics=ok&&C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
        ok=graphics&&r81_setup();
        static const unsigned live_counts[]={60,62,64,64,62,60};
        static const unsigned counts[]={60,60,55,58,60,60};
        unsigned passed=0;
        static const unsigned modes84[]={0,1,1,0,2,0,1,0,1};
        static const unsigned counts84[]={60,60,60,60,60,64,64,60,60};
        unsigned total=r87_pad?4:r86_pad?8:r85_diag?3:r84_suite?9:sizeof counts/sizeof *counts;
        for(unsigned j=0;j<total&&ok&&!aptShouldClose();j++){
            unsigned count=r84_suite?counts84[j]:r83_active?live_counts[j]:counts[j];
            r83_lead=r84_suite?500:j<3?400:500;
            if(r84_suite){
                r84_mode=r85_diag?(j==2):modes84[j];r84_verify=r85_diag?j+1:j>=7?j-6:0;
                unsigned slots=r84_mode==1?6:0;
                if(r86_pad){
                    static const unsigned pool86[]={0,6,8,8,6,0,0,8};
                    slots=pool86[j];r84_mode=slots!=0;r84_verify=j>=6?j-5:0;
                    count=60;
                }
                if(r87_pad){
                    slots=j%2?8:0;r84_mode=slots!=0;r84_verify=j>=2?j-1:0;count=60;
                }
                app_log("r84 start run=%u n=%u mode=%u verify=%u",j,count,r84_mode,r84_verify);
                if(!r84_pool(slots)){ok=0;break;}
            }
            r73_choose(count,1);
            if(!r81_reset(count,!r83_active&&j>=2,!r83_active&&j==0)){ok=0;break;}
            r81_live=r71_active=r71_nohash=1;r71_verify=0;r73_mode=2;
            ok=r51_run(&mode,p,NULL);
            r81_live=r71_active=r71_nohash=0;
            for(unsigned i=0;i<180;i++){free(r69_packed[i]);r69_packed[i]=NULL;}
            ok=ok&&r81_drawn==count&&r73_live_count==0;
            app_log("r82 pool stalls=%u ms=%.2f",r82_stalls,r51_ms(r82_stall));
            app_log("r81 run=%u n=%u grid=%d async=%d ok=%d drawn=%u rectmax=%u uploads=%u peaktex=%u peakq=%u transfer=%.2f prep=%.2f submit=%.2f draw=%.2f fence=%.2f qwait=%.2f qcopy=%.2f",
                j,count,r81_verify_grid,r81_async,ok,r81_drawn,r81_maxrect,r81_uploads,r81_peaktex,r81_peakq,
                r51_ms(r75_transfer),r51_ms(r80_prepare),r51_ms(r80_submit),r51_ms(r75_gpu),
                r51_ms(r81_wait),r51_ms(r81_producer_wait),r51_ms(r81_geometry_copy));
            passed+=ok;
        }
        app_log("r81 suite passed=%u/%u",passed,total);
        if(graphics){r81_cleanup();C3D_Fini();gfxSetWide(false);}
        r87_pad=r86_pad=r85_diag=r84_suite=r84_mode=r84_verify=r84_vram=0;
        r83_active=r73_n=r73_mode=r71_count=r75_mode=r78_mode=r74_flags=r80_bins=r80_timed=r81_defer=0;
        free(data);return;
    }
    if(exchange==11||exchange==12||exchange==13){
        r80_suite=exchange==13;
        r78_suite=exchange==12||r80_suite;
        static const r51_case mode={"r75-pp800",1,800,224,1024,0,0};
        r73_n=36;r73_refs=0;int ok=1;
        memset(r73_col,255,sizeof r73_col);memset(r73_needed,0,sizeof r73_needed);
        for(unsigned i=0;i<36;i++){
            r63_data[i]=p[i].data;r63_len[i]=p[i].n;
            if(!r66_one_slice(p[i].data,p[i].n))ok=0;
            r71_disposable[i]=h264_disposable_access(p[i].data,p[i].n,0);
            r71_targets[i]=r71_disposable[i];r73_refs+=!r71_disposable[i];
        }
        r71_count=36-r73_refs;r75_mode=1;
        if(ok)ok=r73_plan();
        r75_mode=0;r73_choose(7,1);
        for(unsigned i=0;i<36;i++)if(r71_targets[i]){
            r75_save[i]=1;unsigned prev=36;
            for(unsigned j=0;j<36;j++)if(!r71_targets[j]&&r75_pts[j]<r75_pts[i]&&(prev==36||r75_pts[j]>r75_pts[prev]))prev=j;
            if(prev==36){ok=0;break;}r75_prev[i]=prev;r75_save[prev]=1;
            for(unsigned j=0;j<36;j++)if(r75_refs_for[i][j])r75_keep[j]=1;
        }
        r75_keep[0]=r75_save[0]=1;r75_prev[0]=0;
        unsigned keep=0;for(unsigned i=0;i<36;i++)keep+=r75_keep[i];
        app_log("r75 plan pass=%d refs=%u targets=%d textures=%u",ok,r73_refs,r71_count,keep);
        int c3d=ok&&C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
        ok=ok&&c3d;
        r71_nohash=1;
        if(ok)ok=r51_run(&mode,p,NULL);
        if(ok){
            r73_mode=2;r75_capture_on=1;
            r71_capture_count=r73_peak=r73_live_count=0;r71_capture_ticks=0;
            memset(r71_captured,0,sizeof r71_captured);r71_abort=0;
            LightEvent_Init(&r71_event,RESET_ONESHOT);
            ok=r51_run(&mode,p,NULL)&&r75_texcount==keep&&r71_capture_count==r73_need_count;
            r75_capture_on=0;
        }
        app_log("r75 retention pass=%d textures=%u bytes=%u transfer_ms=%.3f oracle_copy_ms=%.3f free=%lu",ok,r75_texcount,r75_texcount*524288,r63_ms(r75_transfer),r63_ms(r75_oraclecopy),(u32)linearSpaceFree());
        if(ok)ok=r75_setup();
        if(ok){
            r75_rects[0]=(r75_rect){.k={.a=0,.b=0,.w=64},.x=0,.y=0,.w=480,.h=272};
            ok=r75_draw(1)&&r75_compare(0,1);
            app_log("r75 identity pass=%d",ok);
        }
        static const int variants[]={0,1,2,2,0};
        unsigned passed=0;
        for(unsigned pass=0;pass<(r78_suite?5:1)&&ok;pass++){
            r78_pass=pass;r78_mode=r78_suite?variants[pass]:0;r78_dump=pass<2;
            if(r80_suite){
                r78_dump=0;r78_mode=pass?2:1;
                r80_timed=pass!=0;r80_bins=pass==2||pass==3;
                r80_prepare=r80_submit=0;r80_draws=r80_groups_used=0;
            }
            if(r78_mode==2){free(r75_grid);r75_grid=NULL;}
            else if(!r75_grid)r75_grid=malloc(480*272*sizeof *r75_grid);
            if(r78_mode!=2&&!r75_grid){ok=0;break;}
            unsigned rendered=0;
            r75_geometry=r75_gpu=0;
            r69_reset_counters();r73_mode=2;r69_mode=3;r65_suite=r65_fused=r66_bypass=1;r74_flags=3;
            r75_mode=2;r71_wait_ticks=0;
            app_log("r78 start pass=%u mode=%d",pass,r78_mode);
            ok=r63_cpu_open();
            for(unsigned i=0;i<36&&ok;i++){
                if(r71_targets[i]){
                    if(r75_grid)memset(r75_grid,255,480*272*sizeof *r75_grid);
                    r75_intra=r75_clamp=0;if(r78_mode)r78_begin();
                }
                r65_src=&r73_marker;r66_hw=NULL;ok=r63_cpu(i);
                if(ok&&r71_targets[i]){
                    ok=r75_render(i);rendered+=ok;
                    hidScanInput();if(hidKeysDown()&KEY_B)break;
                }
            }
            if(ok)ok=avcodec_send_packet(r63_sw,NULL)>=0&&r63_receive();
            ok=ok&&rendered==7&&r63_output==30;
            r63_cpu_close();r67_reset();passed+=ok;
            if(r80_timed)app_log("r80 timed pass=%u bins=%d ok=%d frames=%u groups=%u draws=%u prep_ms=%.3f submit_ms=%.3f draw_ms=%.3f total_ms=%.3f",
                pass,r80_bins,ok,rendered,r80_groups_used,r80_draws,r63_ms(r80_prepare),
                r63_ms(r80_submit),r63_ms(r75_gpu),r63_ms(r80_prepare+r75_gpu));
            app_log("r78 result pass=%u mode=%d ok=%d rendered=%u cpu_ms=%.3f merge_ms=%.3f gpu_ms=%.3f",
                pass,r78_mode,ok,rendered,r63_ms(r63_target_ticks),r63_ms(r75_geometry),r63_ms(r75_gpu));
        }
        app_log("r78 suite passed=%u/%u",passed,r78_suite?5:1);
        r80_suite=r80_bins=r80_timed=0;
        r78_mode=r78_suite=r78_dump=0;
        r75_mode=r75_capture_on=r73_mode=r69_mode=r65_suite=r65_fused=r66_bypass=r67_variant=r74_flags=r71_nohash=r71_count=0;r73_n=0;
        for(unsigned i=0;i<36;i++){free(r69_packed[i]);r69_packed[i]=NULL;}
        if(c3d){r75_cleanup();C3D_Fini();gfxSetWide(false);}
        free(data);return;
    }
    if(exchange==9||exchange==10){
        static const r51_case modes[]={
            {"r73-linear",0,0,0,0,0,0},{"r73-exact",1,0,0,0,0,0},
            {"r73-pp800",1,800,224,800,0,0}};
        for(unsigned length=exchange==10?180:36;length<=180;length+=144){
            r73_n=length;r73_refs=0;int ok=1;
            memset(r73_col,255,sizeof r73_col);memset(r73_needed,0,sizeof r73_needed);
            for(unsigned i=0;i<length;i++){
                r63_data[i]=p[i].data;r63_len[i]=p[i].n;
                if(!r66_one_slice(p[i].data,p[i].n))ok=0;
                r71_disposable[i]=h264_disposable_access(p[i].data,p[i].n,0);
                r71_targets[i]=r71_disposable[i];r73_refs+=!r71_disposable[i];
            }
            r71_count=length-r73_refs;
            if(ok)ok=r73_plan();
            for(unsigned i=0;i<length&&ok;i++)if(r71_targets[i])r73_needed[r73_col[i]]=1;
            r63_nv=malloc(R63_BYTES);ok=ok&&r63_nv!=NULL;
            if(ok){r63_mode=1;r63_raw_ok=0;ok=r51_run(&modes[0],p,NULL)&&r63_raw_ok==length;}
            if(ok){
                r69_reset_counters();r73_mode=3;r69_mode=1;r63_mode=3;r65_suite=r65_fused=r66_bypass=1;
                r63_tw=8;r63_th=4;
                ok=r63_cpu_open();
                if(ok)ok=r51_run(&modes[1],p,NULL);
                if(ok)ok=avcodec_send_packet(r63_sw,NULL)>=0&&r63_receive();
                ok=ok&&r63_output==length&&r63_refs==r73_refs&&r63_targets==(unsigned)r71_count&&!r63_bad&&r69_digest_count==(unsigned)r71_count;
                app_log("r73 exact n=%u pass=%d emitted=%u pixel_bad=%u digests=%u",length,ok,r63_output,r63_bad,r69_digest_count);
                r63_cpu_close();r67_reset();
            }
            r73_mode=r71_count=r69_mode=r63_mode=r65_suite=r65_fused=r66_bypass=r67_variant=0;
            free(r63_nv);r63_nv=NULL;
            u32 oracle[R51_N]={0},out[R51_N]={0};
            if(ok)ok=r51_run(&modes[2],p,oracle);
            if(ok){r71_nohash=1;ok=r51_run(&modes[2],p,NULL);r71_nohash=0;}
            static const unsigned short_n[]={10,10,10,11,12,13};
            static const unsigned short_s[]={0,1,2,1,1,1};
            static const unsigned long_n[]={50,55,60,55};
            static const unsigned long_s[]={1,1,1,0};
            unsigned passed=0,total=exchange==10?12:length==36?6:4;
            static const unsigned flags74[]={0,1,2,3,3,0,0,1,2,3,3,0};
            for(unsigned j=0;j<total&&ok;j++){
                unsigned n=exchange==10?55:length==36?short_n[j]:long_n[j];
                unsigned schedule=exchange==10?1:length==36?short_s[j]:long_s[j];
                if(exchange==10){
                    n=j<6?55:60;schedule=1;r74_flags=flags74[j];
                    app_log("r74 start targets=%u flags=%d run=%u",n,r74_flags,j);
                }
                r73_choose(n,schedule);
                r73_mode=2;r71_active=1;r71_verify=1;r71_nohash=0;
                memset(out,0,sizeof out);
                int repeat=exchange==10&&j%6>=4;
                int good=1;
                if(!repeat)good=r51_run(&modes[2],p,out);
                unsigned bad=0;
                if(good&&!repeat)for(unsigned i=0;i<length;i++)if(!r71_targets[i]&&out[i]!=oracle[i])bad++;
                if(!repeat)app_log("r73 oracle n=%u targets=%u schedule=%u pass=%d mismatches=%u",length,n,schedule,good&&!bad,bad);
                for(unsigned i=0;i<length;i++){free(r69_packed[i]);r69_packed[i]=NULL;}
                if(good&&!bad){
                    r71_verify=0;r71_nohash=1;
                    good=r51_run(&modes[2],p,NULL);
                    for(unsigned i=0;i<length;i++){free(r69_packed[i]);r69_packed[i]=NULL;}
                }
                passed+=good&&!bad;
                r73_mode=r71_active=r71_verify=r71_nohash=r71_count=0;
                if(!good||bad||aptShouldClose())break;
            }
            app_log("r73 suite n=%u passed=%u/%u",length,passed,total);
            r73_n=0;r74_flags=0;
            if(aptShouldClose())break;
        }
        free(data);return;
    }
    if(exchange==8){
        static const r51_case modes[]={
            {"r71-linear",0,0,0,0,0,0},{"r71-tiled",1,0,0,0,0,0},
            {"r71-exact",1,0,0,0,0,0},{"r71-pp800",1,800,224,800,0,0}};
        unsigned eligible=0,refs=0;
        int ok=1;
        for(unsigned i=0;i<36;i++){
            r63_data[i]=p[i].data;r63_len[i]=p[i].n;
            if(!r66_one_slice(p[i].data,p[i].n))ok=0;
            r71_disposable[i]=h264_disposable_access(p[i].data,p[i].n,0);
            r71_targets[i]=r71_disposable[i];eligible+=r71_disposable[i];refs+=!r71_disposable[i];
        }
        app_log("r71 fixture refs=%u disposable=%u",refs,eligible);
        ok=ok&&eligible==13&&refs==23;
        r63_nv=malloc(R63_BYTES);ok=ok&&r63_nv!=NULL;
        for(int i=1;i<=2&&ok;i++){
            r63_mode=i;r63_raw_ok=0;r63_detile_ticks=0;
            ok=r51_run(&modes[i-1],p,NULL)&&r63_raw_ok==36;
        }
        if(ok){
            r69_reset_counters();r71_count=13;r69_mode=1;r63_mode=3;r65_suite=r65_fused=r66_bypass=1;
            ok=r63_cpu_open();
            if(ok)ok=r51_run(&modes[2],p,NULL);
            if(ok)ok=avcodec_send_packet(r63_sw,NULL)>=0&&r63_receive();
            ok=ok&&r63_output==36&&r63_refs==23&&r63_targets==13&&!r63_bad&&r69_digest_count==13;
            app_log("r71 exact control pass=%d emitted=%u pixel_bad=%u digests=%u",ok,r63_output,r63_bad,r69_digest_count);
            r63_cpu_close();r67_reset();
        }
        r71_count=r69_mode=r63_mode=r65_suite=r65_fused=r66_bypass=r67_variant=0;
        free(r63_nv);r63_nv=NULL;
        u32 oracle[R51_N]={0},out[R51_N]={0};
        r69_limit=1;
        if(ok)ok=r51_run(&modes[3],p,oracle);
        if(ok){r71_nohash=1;ok=r51_run(&modes[3],p,NULL);r71_nohash=0;}
        for(unsigned i=0;i<36&&ok;i++)if(!r71_disposable[i]){
            r69_packed[i]=malloc(8160u*64);if(!r69_packed[i])ok=0;
        }
        unsigned passed=0;
        for(int n=7;n<=10&&ok;n++){
            unsigned k=0;
            for(unsigned i=0;i<36;i++){
                r71_targets[i]=0;
                if(r71_disposable[i]){
                    r71_targets[i]=((k+1)*n/13)!=(k*n/13);k++;
                }
            }
            r71_count=n;r71_active=1;r71_verify=1;r71_nohash=0;
            memset(out,0,sizeof out);
            int good=r51_run(&modes[3],p,out);
            unsigned bad=0;
            if(good)for(unsigned i=0;i<36;i++)if(!r71_targets[i]&&out[i]!=oracle[i])bad++;
            app_log("r71 retained oracle count=%d pass=%d pictures=%d mismatches=%u",n,good&&!bad,36-n,bad);
            if(good&&!bad){
                r71_verify=0;r71_nohash=1;
                good=r51_run(&modes[3],p,NULL);
            }
            passed+=good&&!bad;
            r71_active=r71_verify=r71_nohash=0;r71_count=0;
            if(!good||bad||aptShouldClose())break;
        }
        app_log("r71 suite end passed=%u/4",passed);
        for(unsigned i=0;i<36;i++){free(r69_packed[i]);r69_packed[i]=NULL;}
        r69_limit=r71_count=r71_active=r71_verify=r71_nohash=0;
        free(data);return;
    }
    if(exchange==7){
        static const r51_case modes[]={
            {"r69-linear",0,0,0,0,0,0},{"r69-tiled",1,0,0,0,0,0},
            {"r69-exact-control",1,0,0,0,0,0},
            {"r69-pp800",1,800,224,800,0,0}};
        for(unsigned i=0;i<R63_N;i++){r63_data[i]=p[i].data;r63_len[i]=p[i].n;}
        r63_nv=malloc(R63_BYTES);int ok=r63_nv!=NULL;
        for(unsigned i=0;i<R63_N;i++)if(!r66_one_slice(p[i].data,p[i].n))ok=0;
        for(int i=1;i<=2&&ok;i++){
            r63_mode=i;r63_raw_ok=0;r63_detile_ticks=0;
            ok=r51_run(&modes[i-1],p,NULL);
            app_log("r69 raw stage=%d pass=%d matches=%u",i,ok,r63_raw_ok);
        }
        if(ok){
            r69_reset_counters();r69_mode=r69_capture=1;r63_mode=3;r65_suite=r65_fused=r66_bypass=1;
            ok=r63_cpu_open();
            if(ok)ok=r51_run(&modes[2],p,NULL);
            if(ok)ok=avcodec_send_packet(r63_sw,NULL)>=0&&r63_receive();
            ok=ok&&r63_output==30&&r63_refs==23&&r63_targets==7&&!r63_bad&&r69_digest_count==7&&r69_total_mbs==57120;
            app_log("r69 exact control pass=%d emitted=%u pixel_bad=%u digest_count=%u mbs=%u intra=%u",ok,r63_output,r63_bad,r69_digest_count,r69_total_mbs,r69_total_intra);
            r63_cpu_close();r67_reset();
        }
        r69_capture=r69_mode=r63_mode=r65_suite=r65_fused=r66_bypass=r67_variant=0;
        int syntax_ok=ok&&r69_cpu_run(2);
        if(ok)ok=r69_cpu_run(3);
        if(ok){
            u32 a[R51_N]={0},b[R51_N]={0},c[R51_N]={0};
            r69_limit=1;
            ok=r51_run(&modes[3],p,a);
            if(ok){r69_concurrent=1;ok=r51_run(&modes[3],p,b);r69_concurrent=0;}
            if(ok)ok=r51_run(&modes[3],p,c);
            if(ok){
                unsigned bad=0;for(unsigned i=0;i<R63_N;i++)bad+=(a[i]!=b[i])||(a[i]!=c[i]);
                app_log("r69 MVD oracle pictures=36 mismatches=%u",bad);ok=!bad;
            }
        }
        app_log("r69 suite end pass=%d syntax_pass=%d timing_pass=%d",ok&&syntax_ok,syntax_ok,ok);
        for(unsigned i=0;i<36;i++){free(r69_packed[i]);r69_packed[i]=NULL;}
        r69_limit=r69_concurrent=r69_mode=r69_capture=r63_mode=r65_suite=r65_fused=r66_bypass=r67_variant=0;
        r66_hw=r65_src=NULL;free(r63_nv);r63_nv=NULL;free(data);return;
    }
    if(exchange==6){
        static const r51_case modes[]={
            {"r67-linear",0,0,0,0,0,0},{"r67-tiled",1,0,0,0,0,0},
            {"r67-hybrid",1,0,0,0,0,0}};
        for(unsigned i=0;i<R63_N;i++){r63_data[i]=p[i].data;r63_len[i]=p[i].n;}
        r63_nv=malloc(R63_BYTES);int ok=r63_nv!=NULL;
        for(unsigned i=0;i<R63_N;i++)if(!r66_one_slice(p[i].data,p[i].n))ok=0;
        for(int i=1;i<=2&&ok;i++){
            r63_mode=i;r63_raw_ok=0;r63_detile_ticks=0;
            ok=r51_run(&modes[i-1],p,NULL);
            app_log("r67 raw stage=%d pass=%d matches=%u",i,ok,r63_raw_ok);
        }
        unsigned passed=0;
        r63_mode=3;r65_suite=r65_fused=r66_bypass=1;r65_dump=0;
        for(int v=0;v<5&&ok;v++){
            r67_reset();r67_variant=v;r66_bypassed=r66_spatial_checked=0;r66_state_ticks=0;
            memset(r63_seen,0,sizeof r63_seen);memset(r63_expected,0,sizeof r63_expected);
            r63_refs=r63_targets=r63_output=r63_bad=r63_other=0;
            r63_ref_ticks=r63_target_ticks=r63_hash_ticks=0;
            r65_ref_entropy=r65_ref_copy=r65_b_entropy=r65_b_recon=r65_b_other=r65_b_calls=0;
            app_log("r67 start variant=%d",v);
            int pass=r63_cpu_open();
            if(pass)pass=r51_run(&modes[2],p,NULL);
            if(pass)pass=avcodec_send_packet(r63_sw,NULL)>=0&&r63_receive();
            pass=pass&&r63_output==30&&r63_refs==23&&r63_targets==7&&r66_bypassed==23&&!r63_bad;
            app_log("r67 result variant=%d pass=%d refs=%u targets=%u emitted=%u mismatches=%u full=%u blocks=%u copies=%u hits=%u copy_ms=%.3f expand_ms=%.3f ref_ms=%.3f target_ms=%.3f pixels_ms=%.3f entropy_ms=%.3f recon_ms=%.3f",
                v,pass,r63_refs,r63_targets,r63_output,r63_bad,r67_full,r67_blocks,r67_copies,r67_hits,
                r63_ms(r67_copy_ticks),r63_ms(r67_expand_ticks),r63_ms(r63_ref_ticks),r63_ms(r63_target_ticks),
                r63_ms(r65_ref_copy),r63_ms(r65_b_entropy),r63_ms(r65_b_recon));
            r63_cpu_close();r67_reset();passed+=pass;
            if(aptShouldClose())break;
        }
        app_log("r67 suite end passed=%u/5",passed);
        r67_variant=r63_mode=r65_suite=r65_fused=r65_dump=r65_profile=r66_bypass=0;r66_hw=NULL;
        free(r63_nv);r63_nv=NULL;free(data);return;
    }
    if(exchange==3||exchange==4||exchange==5){
        static const r51_case modes[]={
            {"r63-linear-oracle",0,0,0,0,0,0},
            {"r63-tiled-check",1,0,0,0,0,0},
            {"r63-hybrid-reference-import",1,0,0,0,0,0}};
        for(unsigned i=0;i<R63_N;i++){r63_data[i]=p[i].data;r63_len[i]=p[i].n;}
        r63_nv=malloc(R63_BYTES);
        int ok=r63_nv!=NULL;
        r65_suite=exchange>=4;
        if(exchange==5){
            for(unsigned j=0;j<R63_N;j++)if(!r66_one_slice(p[j].data,p[j].n))ok=0;
            r66_bypassed=r66_spatial_checked=0;r66_state_ticks=0;
        }
        for(int i=1;i<=(r65_suite?4:3)&&ok;i++){
            if(exchange==5&&i==3)continue;
            r66_bypass=exchange==5&&i==4;
            r63_mode=i==4?3:i;r63_raw_ok=0;r63_detile_ticks=0;
            r65_fused=i==4;r65_dump=i==4&&exchange==4;
            if(i>=3){
                memset(r63_seen,0,sizeof r63_seen);memset(r63_expected,0,sizeof r63_expected);
                r63_refs=r63_targets=r63_output=r63_bad=r63_other=0;
                r63_ref_ticks=r63_target_ticks=r63_hash_ticks=0;
                r65_ref_entropy=r65_ref_copy=r65_b_entropy=r65_b_recon=r65_b_other=r65_b_calls=0;
                ok=r63_cpu_open();
            }
            if(ok)ok=r51_run(&modes[(i==4?3:i)-1],p,NULL);
            if(i>=3){
                if(ok)ok=avcodec_send_packet(r63_sw,NULL)>=0&&r63_receive();
                ok=ok&&r63_output==r63_refs+r63_targets&&r63_targets>0;
                app_log("r63 hybrid pass=%d imported_refs=%u targets=%u emitted=%u mismatches=%u ref_ms=%.3f target_ms=%.3f hash_ms=%.3f",
                    ok,r63_refs,r63_targets,r63_output,r63_bad,r63_ms(r63_ref_ticks),r63_ms(r63_target_ticks),r63_ms(r63_hash_ticks));
                if(r65_suite)app_log("r65 profile fused=%d refs=%u targets=%u ref_entropy_ms=%.3f copy_ms=%.3f target_entropy_ms=%.3f recon_ms=%.3f other_ms=%.3f target_mbs=%llu metadata=%u",
                    r65_fused,r63_refs,r63_targets,r63_ms(r65_ref_entropy),r63_ms(r65_ref_copy),
                    r63_ms(r65_b_entropy),r63_ms(r65_b_recon),r63_ms(r65_b_other),r65_b_calls,r65_meta_count);
                if(r66_bypass){
                    app_log("r66 bypass refs=%u spatial_slices=%u state_ms=%.3f exact=%d",
                        r66_bypassed,r66_spatial_checked,r63_ms(r66_state_ticks),ok&&!r63_bad);
                    ok=ok&&r66_bypassed==r63_refs&&r66_spatial_checked>0;
                }
                r63_cpu_close();
                if(r65_suite&&r63_bad)ok=0;
            }
            app_log("r63 stage=%d pass=%d raw_matches=%u detile_ms=%.3f",i,ok,r63_raw_ok,r63_ms(r63_detile_ticks));
        }
        app_log("r63 suite end pass=%d exact=%d",ok,ok&&!r63_bad);
        r63_mode=r65_suite=r65_fused=r65_dump=r65_profile=r66_bypass=0;r66_hw=NULL;free(r63_nv);r63_nv=NULL;free(data);return;
    }
    if(exchange==2){
        static const r51_case lab[]={
          {"r62-combined",1,800,224,800,0,0},
          {"r62-detached-all",1,800,224,800,0,1},
          {"r62-detached-80pct",1,800,224,800,0,2},
          {"r62-raw-control",1,0,0,0,0,0}};
        u32 a[R51_N]={0},b[R51_N]={0},d[R51_N]={0};
        int ok=r51_run(&lab[0],p,a);
        if(ok)ok=r51_run(&lab[1],p,b);
        if(ok){
            unsigned bad=0;for(unsigned i=0;i<R51_N;i++)bad+=a[i]!=b[i];
            app_log("r62 combined-vs-standalone pictures=180 mismatches=%u",bad);
            ok=r51_run(&lab[2],p,d);
        }
        if(ok){
            unsigned bad=0,ref=0;
            for(unsigned i=0;i<R51_N;i++){
                if(i%5!=4)bad+=b[i]!=d[i];
                else if(!h264_disposable_access(p[i].data,p[i].n,0))ref++;
            }
            app_log("r62 selective oracle pictures=144 mismatches=%u omitted_non_disposable=%u",bad,ref);
            ok=r51_run(&lab[3],p,NULL)&&!bad;
        }
        app_log("r62 suite end pass=%d",ok);free(data);return;
    }
    if(exchange){
        static const r51_case ex[]={
          {"swap-control400",1,512,224,512,0,0},{"swap400",1,512,224,512,1,0},
          {"swap-control800",1,800,224,1024,0,0},{"swap800",1,800,224,1024,1,0}};
        u32 a[R51_N],b[R51_N];
        for(unsigned i=0;i<4;i+=2){
            if(!r51_run(&ex[i],p,a)||!r51_run(&ex[i+1],p,b))break;
            unsigned bad=0;for(unsigned j=0;j<R51_N;j++)bad+=a[j]!=b[j];
            app_log("r52 swap oracle %s pictures=%u mismatches=%u",ex[i+1].name,R51_N,bad);
            if(bad)break;
        }
        free(data);app_log("r52 suite end");return;
    }
    u32 normal[R51_N]={0},stride[R51_N]={0};int wide=0,aligned=0;
    for(unsigned i=0;i<sizeof cases/sizeof cases[0];i++){
        int pass=r51_run(&cases[i],p,i==5?normal:i==6?stride:NULL);
        if(i==5)wide=pass;
        if(i==6)aligned=pass;
        if(!pass){app_log("r51 stopped on case %u",i);break;}
    }
    if(wide&&aligned){unsigned mismatch=0;for(unsigned i=0;i<R51_N;i++)mismatch+=normal[i]!=stride[i];
        app_log("r51 stride oracle pictures=%u mismatches=%u",R51_N,mismatch);}
    free(data);app_log("r51 suite end");
}
#undef R51_CMD
