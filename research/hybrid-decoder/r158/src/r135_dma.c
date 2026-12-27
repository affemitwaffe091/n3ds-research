/* Standalone standard PPF transfer overlap witness, not live player.
 * The only concurrent work is local CPU projection on different memory.
 * Texture source and destination remain exclusively owned until queue
 * fence; no custom MMIO, DMA service, DSP, or external aliases. */
#include <3ds.h>
#include <citro3d.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include "r133_packed.h"
extern void app_log(const char *fmt,...);
extern void C3Di_RenderQueueWaitDone(void);
enum {DW=1024,DH=232,DT=256,MB=8160};
static unsigned morton(unsigned x,unsigned y){
    return (x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);
}
static uint16_t pixel(unsigned x,unsigned y){return (uint16_t)(((x*13+y*7)^(x>>3)^(y<<4))&65535u);}
static int verify(C3D_Tex *t){
    if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)t->data,DW*DT*2)))return 0;
    uint16_t *d=t->data;
    for(unsigned y=0;y<DH;y++)for(unsigned x=0;x<DW;x++){
        unsigned off=((y/8)*(DW/8)+x/8)*64+morton(x,y);
        if(d[off]!=pixel(x,y))return 0;
    }
    /* Full untouched tile rows north/south beyond the transfer. */
    for(unsigned i=DW*DH;i<DW*DT;i++)if(d[i]!=0x5a5a)return 0;
    return 1;
}
static uint32_t cpu_work(const uint8_t *packed,uint8_t *out){
    uint32_t digest=2166136261u;
    for(unsigned i=0;i<MB;i++){
        if(!r133_project_mb(packed+64*i,out+i))return 0;
        digest=(digest^out[i])*16777619u;
    }
    return digest;
}
static double ms(u64 t){return t*1000.0/SYSCLOCK_ARM11;}
static int arm(int overlap,C3D_Tex *dest,uint16_t *source,const uint8_t *packed,uint8_t *projection,uint32_t expect,unsigned i){
    uint16_t *d=dest->data;
    for(unsigned j=0;j<DW*DT;j++)d[j]=0x5a5a;
    if(R_FAILED(GSPGPU_FlushDataCache(d,DW*DT*2)))return 0;
    u32 flags=GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(1)|
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB565)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB565);
    u64 t=svcGetSystemTick(),begin=t,submitted,cpu,done;
    if(overlap){
        /* Citro3D's documented frame queue: the in-frame transfer is
         * enqueued with the frame, actually submitted at FrameEnd. */
        if(!C3D_FrameBegin(0))return 0;
        C3D_SyncDisplayTransfer((u32*)source,GX_BUFFER_DIM(DW,DH),dest->data,GX_BUFFER_DIM(DW,DH),flags);
        C3D_FrameEnd(0);
    }else{
        C3D_SyncDisplayTransfer((u32*)source,GX_BUFFER_DIM(DW,DH),dest->data,GX_BUFFER_DIM(DW,DH),flags);
        C3Di_RenderQueueWaitDone();
    }
    submitted=svcGetSystemTick();
    uint32_t got=cpu_work(packed,projection);
    cpu=svcGetSystemTick();
    C3Di_RenderQueueWaitDone();
    done=svcGetSystemTick();
    int ok=got==expect&&verify(dest);
    app_log("r135 owner DMA arm=%u overlap=%d pass=%d submit_ms=%.3f cpu_ms=%.3f fence_ms=%.3f elapsed_ms=%.3f digest=%08lx",
        i,overlap,ok,ms(submitted-begin),ms(cpu-submitted),ms(done-cpu),ms(done-t),(unsigned long)got);
    return ok;
}
int r135_dma_probe(void){
    if(!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))return 0;
    C3D_Tex dest={0};int tex=0,ok=0;
    uint16_t *src=linearAlloc(DW*DH*2);
    uint8_t *packed=malloc(MB*64),*projection=malloc(MB);
    if(!src||!packed||!projection||!C3D_TexInit(&dest,DW,DT,GPU_RGB565))goto out;
    tex=1;
    for(unsigned y=0;y<DH;y++)for(unsigned x=0;x<DW;x++)src[y*DW+x]=pixel(x,y);
    if(R_FAILED(GSPGPU_FlushDataCache(src,DW*DH*2)))goto out;
    /* Deterministic independent valid packed vectors, entirely in
       ordinary CPU-owned memory, no firmware or media data. */
    for(unsigned i=0;i<MB;i++)for(unsigned j=0;j<16;j++){
        uint32_t a=((i*13+j*3)&16383u)<<18|((i+j*7)&8191u)<<5;
        if(!j)a|=i%4!=0;
        packed[i*64+j*4]=a>>24;packed[i*64+j*4+1]=a>>16;
        packed[i*64+j*4+2]=a>>8;packed[i*64+j*4+3]=a;
    }
    uint32_t expected=cpu_work(packed,projection);if(!expected)goto out;
    static const int order[]={0,1,1,0,1,0,0,1};
    for(unsigned i=0;i<sizeof order/sizeof order[0];i++)
        if(!arm(order[i],&dest,src,packed,projection,expected,i))goto out;
    ok=1;
out:
    C3Di_RenderQueueWaitDone();
    if(tex)C3D_TexDelete(&dest);
    if(src)linearFree(src);
    free(packed);free(projection);
    C3D_Fini();
    app_log("r135 isolated owner DMA pass=%d",ok);
    return ok;
}
