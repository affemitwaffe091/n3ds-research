/* Native tiled scaling QA. Raw MVD storage is read only inside authoritative
 * pop; every downstream DMA source is separately owned. Y2R accepts planar
 * 4:2:0, not NV12, so split UV directly while reducing. */
#include <3ds/services/y2r.h>
static int r117_mode,r117_live,r117_quality;
static Thread r117_worker_thread;
static LightEvent r117_event;
static unsigned r117_job,r117_quit,r117_job_id;
static u64 r117_backpressure,r117_overlap_begin,r117_overlap_ticks;
static unsigned r117_quality_id,r117_quality_n;
static u16 *r117_quality_pixels;
static int r117_wait_upload(void);
static int r117_publish(unsigned id);
static void r117_worker(void *arg);
static int r117_drain(void);

static unsigned r117_w,r117_h,r117_pitch,r117_n,r117_guard_bad,r117_layout_bad;
static u8 *r117_yuv,*r117_rgb;
static unsigned r117_y2r,r117_started;
static u64 r117_cache,r117_sample,r117_convert,r117_dma,r117_wait;
static unsigned r117_x[1024],r117_uvx[512],r117_y[272],r117_uvy[136];
static unsigned r117_tileoff(unsigned x,unsigned y){
    return (y>>2)*7680+(x>>3)*32+(y&3)*8+(x&7);
}
static unsigned r117_clip(int x){return x<0?0:x>255?255:x;}
static u16 r117_pixel(unsigned y,unsigned u,unsigned v){
    int c=298*((int)y-16),d=(int)u-128,e=(int)v-128;
    unsigned r=r117_clip((c+409*e+128)>>8),g=r117_clip((c-100*d-208*e+128)>>8),b=r117_clip((c+516*d+128)>>8);
    return (r>>3)<<11|(g>>2)<<5|(b>>3);
}
/* Independent GPU color conversion probe. Luma L8 + quarter-resolution
 * chroma contribution RGBA8 lookup; TEV combines, subtracts bias and
 * scales. Output is a fenced offscreen framebuffer, not yet a live texture. */
static C3D_Tex r117_gt[2];
static C3D_RenderTarget *r117_grt;
static DVLB_s *r117_gbin;
static shaderProgram_s r117_gprog;
static int r117_ginit,r117_gtex,r117_gprog_ok;
static r75_vertex *r117_gv;
static u32 *r117_glut,*r117_gread;
static u64 r117_gpack,r117_gdraw,r117_gverify;
static unsigned r117_gverified;
static void r117_gpu_stop(void){
    if(r117_ginit){
        C3D_FrameSync();C3Di_RenderQueueWaitDone();
        if(r117_grt)C3D_RenderTargetDelete(r117_grt);
        while(r117_gtex)C3D_TexDelete(&r117_gt[--r117_gtex]);
        if(r117_gprog_ok)shaderProgramFree(&r117_gprog);
        if(r117_gbin)DVLB_Free(r117_gbin);
        C3D_Fini();
    }
    if(r117_gv)linearFree(r117_gv);
    if(r117_gread)linearFree(r117_gread);
    free(r117_glut);
    r117_ginit=r117_gprog_ok=0;r117_grt=NULL;r117_gbin=NULL;
    r117_gv=NULL;r117_gread=r117_glut=NULL;
}
static int r117_gpu_init(void){
    r117_gpack=r117_gdraw=r117_gverify=0;r117_gverified=0;
    if(!(r117_ginit=C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)))return 0;
    if(!C3D_TexInit(&r117_gt[0],512,512,GPU_L8))return 0;
    r117_gtex++;
    if(!C3D_TexInit(&r117_gt[1],256,256,GPU_RGBA8))return 0;
    r117_gtex++;
    for(unsigned i=0;i<2;i++){
        C3D_TexSetFilter(&r117_gt[i],GPU_NEAREST,GPU_NEAREST);
        C3D_TexSetWrap(&r117_gt[i],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    }
    r117_grt=C3D_RenderTargetCreate(480,272,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8);
    r117_gv=linearAlloc(6*sizeof *r117_gv);r117_gread=linearAlloc(480*272*4);
    r117_glut=malloc(65536*4);
    if(!r117_grt||!r117_gv||!r117_gread||!r117_glut)return 0;
    for(unsigned u=0;u<256;u++)for(unsigned v=0;v<256;v++){
        unsigned r=(409*v+512)/1024,g=(100*(255-u)+208*(255-v)+512)/1024,b=(516*u+512)/1024;
        r117_glut[u*256+v]=(r<<24)|(g<<16)|(b<<8)|255;
    }
    float u=480.f/512.f,v=272.f/512.f;
    r75_vertex verts[]={{-1,1,0,0,0,0},{-1,-1,0,v,0,v},{1,-1,u,v,u,v},
        {-1,1,0,0,0,0},{1,-1,u,v,u,v},{1,1,u,0,u,0}};
    memcpy(r117_gv,verts,sizeof verts);GSPGPU_FlushDataCache(r117_gv,sizeof verts);
    r117_gbin=DVLB_ParseFile((u32*)_binary_r75_shbin_start,_binary_r75_shbin_end-_binary_r75_shbin_start);
    if(!r117_gbin||!r117_gbin->numDVLE)return 0;
    shaderProgramInit(&r117_gprog);r117_gprog_ok=1;
    shaderProgramSetVsh(&r117_gprog,&r117_gbin->DVLE[0]);
    return 1;
}
static int r117_gpu_convert(void){
    u64 t=svcGetSystemTick();
    const unsigned n=480*272;
    u8 *yd=r117_gt[0].data;u32 *uv=r117_gt[1].data;
    const u8 *yp=r117_yuv,*up=yp+n,*vp=up+n/4;
    for(unsigned y=0;y<272;y+=8)for(unsigned x=0;x<480;x+=8){
        unsigned dst=((y/8)*64+x/8)*64;
        for(unsigned j=0;j<8;j++)for(unsigned i=0;i<8;i++)
            yd[dst+r52_morton(i,j)]=yp[(y+j)*480+x+i];
    }
    for(unsigned y=0;y<136;y+=8)for(unsigned x=0;x<240;x+=8){
        unsigned dst=((y/8)*32+x/8)*64;
        for(unsigned j=0;j<8;j++)for(unsigned i=0;i<8;i++){
            unsigned k=(y+j)*240+x+i;
            uv[dst+r52_morton(i,j)]=r117_glut[up[k]*256+vp[k]];
        }
    }
    C3D_TexFlush(&r117_gt[0]);C3D_TexFlush(&r117_gt[1]);
    r117_gpack+=svcGetSystemTick()-t;t=svcGetSystemTick();
    if(!C3D_FrameBegin(0))return 0;
    if(!C3D_FrameDrawOn(r117_grt)){C3D_FrameEnd(0);return 0;}
    C3D_BindProgram(&r117_gprog);
    C3D_AttrInfo ai;AttrInfo_Init(&ai);AttrInfo_AddLoader(&ai,0,GPU_FLOAT,4);AttrInfo_AddLoader(&ai,1,GPU_FLOAT,2);
    C3D_SetAttrInfo(&ai);
    C3D_BufInfo bi;BufInfo_Init(&bi);BufInfo_Add(&bi,r117_gv,sizeof *r117_gv,2,0x10);C3D_SetBufInfo(&bi);
    C3D_SetViewport(0,0,480,272);
    C3D_CullFace(GPU_CULL_NONE);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_ALL);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
    C3D_TexBind(0,&r117_gt[0]);C3D_TexBind(1,&r117_gt[1]);
    for(unsigned j=0;j<6;j++)C3D_TexEnvInit(C3D_GetTexEnv(j));
    C3D_TexEnv *e=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_CONSTANT,0);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);C3D_TexEnvColor(e,0xff4a4a4a);
    e=C3D_GetTexEnv(1);C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_TEXTURE1,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_ADD);
    e=C3D_GetTexEnv(2);C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_CONSTANT,0);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_SUBTRACT);C3D_TexEnvColor(e,0xff452b38);C3D_TexEnvScale(e,C3D_RGB,GPU_TEVSCALE_4);
    C3D_DrawArrays(GPU_TRIANGLES,0,6);C3D_FrameEnd(0);C3Di_RenderQueueWaitDone();
    r117_gdraw+=svcGetSystemTick()-t;
    if(!r117_gverified){
        t=svcGetSystemTick();
        C3D_SyncDisplayTransfer(r117_grt->frameBuf.colorBuf,GX_BUFFER_DIM(480,272),r117_gread,GX_BUFFER_DIM(480,272),
            GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8));
        C3Di_RenderQueueWaitDone();
        if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)r117_gread,n*4)))return 0;
        unsigned best=~0u,bestmax=0,bestorient=0;
        for(unsigned f=0;f<4;f++){
            unsigned err=0,max=0;
            for(unsigned y=4;y<272;y+=8)for(unsigned x=4;x<480;x+=8){
                unsigned k=y*480+x,c=(y/2)*240+x/2;
                unsigned xx=f&1?479-x:x,yy=f&2?271-y:y;
                u32 a=r117_gread[yy*480+xx];
                int Y=298*((int)yp[k]-16),U=(int)up[c]-128,V=(int)vp[c]-128;
                unsigned rgb[]={r117_clip((Y+409*V+128)>>8),r117_clip((Y-100*U-208*V+128)>>8),r117_clip((Y+516*U+128)>>8)};
                for(unsigned j=0;j<3;j++){unsigned d=abs((int)((a>>(24-8*j))&255)-(int)rgb[j]);err+=d;if(d>max)max=d;}
            }
            if(err<best){best=err;bestmax=max;bestorient=f;}
        }
        r117_gverify+=svcGetSystemTick()-t;
        app_log("r117 GPU oracle samples=2040 mean=%.3f max=%u orientation=%u",best/(2040.0*3),bestmax,bestorient);
        if(best/(2040.0*3)>5.0||bestmax>16)return 0;
        r117_gverified=1;
    }
    return 1;
}
static void r117_stop(void){
    if(r117_mode==8)r117_gpu_stop();
    if(r117_worker_thread){
        __atomic_store_n(&r117_quit,1,__ATOMIC_RELEASE);LightEvent_Signal(&r117_event);
        if(threadJoin(r117_worker_thread,2000000000LL)!=0)svcExitProcess();
        threadFree(r117_worker_thread);r117_worker_thread=NULL;
    }
    if(r117_y2r){
        if(r117_started){
            bool busy=true;Result rc=Y2RU_StopConversion();
            if(R_FAILED(rc))svcExitProcess();
            for(unsigned k=0;k<200&&busy;k++){
                if(R_FAILED(Y2RU_IsBusyConversion(&busy)))svcExitProcess();
                if(busy)svcSleepThread(1000000);
            }
            if(busy)svcExitProcess();
        }
        y2rExit();r117_y2r=r117_started=0;
    }
    if(r117_yuv)linearFree(r117_yuv);
    if(r117_rgb)linearFree(r117_rgb);
    r117_yuv=r117_rgb=NULL;
}
static int r117_init(void){
    if(r117_mode<2)return 1;
    r117_w=(r117_mode==4||r117_mode==5||r117_mode==7)?800:480;r117_h=r117_w==800?224:272;
    r117_pitch=r117_w==800?1024:480;
    unsigned n=r117_pitch*r117_h;
    r117_n=r117_guard_bad=r117_layout_bad=0;
    r117_cache=r117_sample=r117_convert=r117_dma=r117_wait=r117_backpressure=r117_overlap_begin=r117_overlap_ticks=0;
    r117_job=r117_quit=0;
    r117_yuv=linearAlloc(n*3/2);r117_rgb=linearAlloc(n*2+4096+16384);
    if(!r117_yuv||!r117_rgb)return 0;
    memset(r117_rgb,0xa5,n*2+4096+16384);
    if(R_FAILED(GSPGPU_FlushDataCache(r117_rgb,n*2+4096+16384)))return 0;
    for(unsigned x=0;x<r117_pitch;x++){
        unsigned a=x<r117_w?x:r117_w-1;
        r117_x[x]=r117_tileoff((a*1920+960)/r117_w,0);
    }
    for(unsigned x=0;x<r117_pitch/2;x++){
        unsigned a=x<r117_w/2?x:r117_w/2-1;
        r117_uvx[x]=r117_tileoff(2*((a*960+480)/(r117_w/2)),0);
    }
    for(unsigned y=0;y<r117_h;y++)r117_y[y]=r117_tileoff(0,(y*1088+544)/r117_h);
    for(unsigned y=0;y<r117_h/2;y++)r117_uvy[y]=r117_tileoff(0,(y*544+272)/(r117_h/2));
    if(r117_mode==2||r117_mode==4||r117_mode==6||r117_mode==7){
        Result rc=y2rInit();
        app_log("r117 y2r init rc=%08lx",rc);
        if(R_FAILED(rc))return 0;
        r117_y2r=1;
        Y2RU_ConversionParams p={.input_format=INPUT_YUV420_INDIV_8,.output_format=OUTPUT_RGB_16_565,
            .rotation=ROTATION_NONE,.block_alignment=r117_w==480?BLOCK_8_BY_8:BLOCK_LINE,
            .input_line_width=r117_pitch,.input_lines=r117_h,.standard_coefficient=COEFFICIENT_ITU_R_BT_601_SCALING,.alpha=255};
        if(R_FAILED(rc=Y2RU_SetConversionParams(&p))||R_FAILED(rc=Y2RU_SetSpacialDithering(false))||
           R_FAILED(rc=Y2RU_SetTemporalDithering(false))){app_log("r117 y2r setup rc=%08lx",rc);return 0;}
    }
    if(r117_mode==8&&!r117_gpu_init())return 0;
    if(r117_mode==6||r117_mode==7){
        LightEvent_Init(&r117_event,RESET_ONESHOT);
        r117_worker_thread=threadCreate(r117_worker,NULL,32*1024,0x31,0,false);
        if(!r117_worker_thread){app_log("r117 async thread creation failed");return 0;}
    }
    return 1;
}
static void r117_extract(const u8 *src){
    unsigned w=r117_pitch,h=r117_h,n=w*h;
    u8 *yd=r117_yuv,*ud=yd+n,*vd=ud+n/4;
    if(r117_mode==6||r117_mode==8){
        /* Exact center-sample 4:1 reduction: each 8x4 luma tile supplies
         * two Y pixels; each chroma tile supplies one UV pair. */
        for(unsigned y=0;y<h;y++){
            const u8 *s=src+y*7680+16;
            u16 *d=(u16*)yd;
            for(unsigned x=0;x<240;x++,s+=32)
                *d++=(u16)(s[2]|(s[6]<<8));
            yd+=480;
        }
        src+=R63_Y;
        for(unsigned y=0;y<h/2;y++){
            const u8 *s=src+y*7680+16;
            for(unsigned x=0;x<240;x++,s+=32){*ud++=s[4];*vd++=s[5];}
        }
        return;
    }
    if(r117_mode==7){
        for(unsigned y=0;y<h;y++){
            const u8 *s=src+r117_y[y];unsigned x=0;
            for(;x<800;x+=4){
                yd[x]=s[r117_x[x]];yd[x+1]=s[r117_x[x+1]];
                yd[x+2]=s[r117_x[x+2]];yd[x+3]=s[r117_x[x+3]];
            }
            memset(yd+800,yd[799],224);yd+=w;
        }
        src+=R63_Y;
        for(unsigned y=0;y<h/2;y++){
            const u8 *s=src+r117_uvy[y];
            for(unsigned x=0;x<400;x++){
                unsigned a=r117_uvx[x];ud[x]=s[a];vd[x]=s[a+1];
            }
            memset(ud+400,ud[399],112);memset(vd+400,vd[399],112);
            ud+=w/2;vd+=w/2;
        }
        return;
    }
    for(unsigned y=0;y<h;y++){
        const u8 *s=src+r117_y[y];
        for(unsigned x=0;x<w;x++)*yd++=s[r117_x[x]];
    }
    src+=R63_Y;
    for(unsigned y=0;y<h/2;y++){
        const u8 *s=src+r117_uvy[y];
        for(unsigned x=0;x<w/2;x++){unsigned a=r117_uvx[x];*ud++=s[a];*vd++=s[a+1];}
    }
}
static int r117_convert_rgb(void){
    if(r117_mode==8)return r117_gpu_convert();
    unsigned w=r117_pitch,h=r117_h,n=w*h;
    if(r117_y2r){
        u64 t=svcGetSystemTick();Result rc;
        if(R_FAILED(rc=GSPGPU_FlushDataCache(r117_yuv,n*3/2))||
           R_FAILED(rc=Y2RU_SetSendingY(r117_yuv,n,w,0))||
           R_FAILED(rc=Y2RU_SetSendingU(r117_yuv+n,n/4,w/2,0))||
           R_FAILED(rc=Y2RU_SetSendingV(r117_yuv+n+n/4,n/4,w/2,0))||
           R_FAILED(rc=Y2RU_SetReceiving(r117_rgb,n*2,w*8,0))||
           R_FAILED(rc=Y2RU_StartConversion())){app_log("r117 DMA setup rc=%08lx",rc);return 0;}
        r117_started=1;r117_dma+=svcGetSystemTick()-t;t=svcGetSystemTick();
        bool busy=true,done=false;
        while(busy||!done){
            if(R_FAILED(Y2RU_IsBusyConversion(&busy))||R_FAILED(Y2RU_IsDoneReceiving(&done))||
                svcGetSystemTick()-t>SYSCLOCK_ARM11/2){app_log("r117 DMA completion failed");return 0;}
            if(busy||!done)svcSleepThread(100000);
        }
        r117_started=0;r117_wait+=svcGetSystemTick()-t;
        if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)r117_rgb,n*2)))return 0;
    }else{
        const u8 *yp=r117_yuv,*up=yp+n,*vp=up+n/4;u16 *d=(u16*)r117_rgb;
        for(unsigned y=0;y<h;y++){
            const u8 *u=up+(y/2)*(w/2),*v=vp+(y/2)*(w/2);
            for(unsigned x=0;x<w;x+=2){
                unsigned a=*u++,b=*v++;
                *d++=r117_pixel(*yp++,a,b);*d++=r117_pixel(*yp++,a,b);
            }
        }
        if(R_FAILED(GSPGPU_FlushDataCache(r117_rgb,n*2)))return 0;
    }
    return 1;
}
static int r117_check(const u8 *src,unsigned id){
    unsigned w=r117_pitch,h=r117_h,n=w*h;
    /* Full reduced YUV comparison against independently computed tile coordinates.
     * Sample RGB every 8x8 grid, compare component order/range to CPU oracle. */
    unsigned bad=0,max=0,errors=0,samples=0;
    for(unsigned y=0;y<h;y+=8)for(unsigned x=0;x<r117_w;x+=8){
        unsigned xx=(x*1920+960)/r117_w,yy=(y*1088+544)/h;
        unsigned off=((yy/4)*240+xx/8)*32+(yy%4)*8+xx%8;
        unsigned ux=2*((x/2*960+480)/(r117_w/2)),uy=(y/2*544+272)/(h/2);
        unsigned co=((uy/4)*240+ux/8)*32+(uy%4)*8+ux%8;
        unsigned Y=src[off],U=src[R63_Y+co],V=src[R63_Y+co+1];
        unsigned k=y*w+x,c=(y/2)*(w/2)+x/2;
        bad+=r117_yuv[k]!=Y||r117_yuv[n+c]!=U||r117_yuv[n+n/4+c]!=V;
        unsigned pos=(r117_y2r&&r117_w==480)?((y/8)*(w/8)+x/8)*64+r52_morton(x%8,y%8):k;
        u16 a=((u16*)r117_rgb)[pos],b=r117_pixel(Y,U,V);
        unsigned er=abs((int)(a>>11)-(int)(b>>11)),eg=abs((int)((a>>5)&63)-(int)((b>>5)&63)),eb=abs((int)(a&31)-(int)(b&31));
        unsigned m=er>eg?er:eg;if(eb>m)m=eb;if(m>max)max=m;
        errors+=er+eg+eb;samples++;
    }
    if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)(r117_rgb+n*2),4096)))return 0;
    for(unsigned i=0;i<4096;i++)if(r117_rgb[n*2+i]!=0xa5){r117_guard_bad++;return 0;}
    r117_layout_bad+=bad;
    app_log("r117 oracle id=%u samples=%u yuv_bad=%u rgb_component_error_sum=%u max=%u",id,samples,bad,errors,max);
    return !bad&&max<=3;
}
static void r117_quality_copy(const u8 *src,unsigned pitch,unsigned id){
    if(!r117_quality||r117_quality_n||id!=0)return;
    r117_quality_pixels=malloc(800*224*2);
    if(!r117_quality_pixels)return;
    for(unsigned y=0;y<224;y++)memcpy(r117_quality_pixels+y*800,src+y*pitch*2,1600);
    r117_quality_n=800*224;r117_quality_id=id;
}
static void r117_quality_dump(unsigned run){
    if(r117_quality_pixels){
        char path[128];snprintf(path,sizeof path,DIR "/r117-rgb-%u.raw",run);
        FILE *f=fopen(path,"wb");
        if(f){fwrite(r117_quality_pixels,2,r117_quality_n,f);fclose(f);}
        free(r117_quality_pixels);r117_quality_pixels=NULL;
    }
    r117_quality_n=0;
}
static int r117_drain(void){
    if(!r117_worker_thread)return 1;
    u64 t=svcGetSystemTick();
    while(__atomic_load_n(&r117_job,__ATOMIC_ACQUIRE)==1){
        if(svcGetSystemTick()-t>SYSCLOCK_ARM11)return 0;
        svcSleepThread(100000);
    }
    r117_backpressure+=svcGetSystemTick()-t;
    return __atomic_load_n(&r117_job,__ATOMIC_ACQUIRE)==0;
}
static void r117_worker(void *arg){
    (void)arg;
    for(;;){
        if(__atomic_load_n(&r117_job,__ATOMIC_ACQUIRE)!=1){
            if(__atomic_load_n(&r117_quit,__ATOMIC_ACQUIRE))break;
            LightEvent_WaitTimeout(&r117_event,1000000);continue;
        }
        u64 t=svcGetSystemTick();
        int ok=r117_convert_rgb();
        r117_convert+=svcGetSystemTick()-t;
        if(ok){r117_n++;if(r117_live)ok=r117_publish(r117_job_id);}
        __atomic_store_n(&r117_job,ok?0:2,__ATOMIC_RELEASE);
    }
}
static int r117_raw(r51_ctx *c,unsigned id,unsigned layout,u32 bus){
    if(r117_mode<2)return 1;
    u32 base=osConvertVirtToPhys(c->work);
    if(layout!=1||bus<base||c->worksize<R63_BYTES||bus-base>c->worksize-R63_BYTES)return 0;
    if(!r117_drain())return 0;
    if(r117_live&&!r117_wait_upload())return 0;
    u8 *src=c->work+bus-base;u64 t=svcGetSystemTick();
    if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,R63_BYTES)))return 0;
    r117_cache+=svcGetSystemTick()-t;t=svcGetSystemTick();
    r117_extract(src);r117_sample+=svcGetSystemTick()-t;t=svcGetSystemTick();
    if(r117_worker_thread&&r117_n){
        r117_job_id=id;__atomic_store_n(&r117_job,1,__ATOMIC_RELEASE);
        LightEvent_Signal(&r117_event);
        return 1;
    }
    if(!r117_convert_rgb())return 0;
    r117_convert+=svcGetSystemTick()-t;
    if(r117_mode!=8&&r117_n==0&&!r117_check(src,id))return 0;
    if(r117_w==800)r117_quality_copy(r117_rgb,r117_pitch,id);
    r117_n++;
    return !r117_live||r117_publish(id);
}
static void r117_report(void){
    if(r117_mode==8)app_log("r117 GPU cost packed_ms=%.3f draw_ms=%.3f verify_ms=%.3f verified=%u",r51_ms(r117_gpack),r51_ms(r117_gdraw),r51_ms(r117_gverify),r117_gverified);
    if(r117_mode>=2)app_log("r117 conversion mode=%d n=%u %ux%u pitch=%u cache_ms=%.3f sample_ms=%.3f convert_ms=%.3f dma_setup_ms=%.3f dma_wait_ms=%.3f guard_bad=%u layout_bad=%u backpressure_ms=%.3f",
        r117_mode,r117_n,r117_w,r117_h,r117_pitch,r51_ms(r117_cache),r51_ms(r117_sample),r51_ms(r117_convert),
        r51_ms(r117_dma),r51_ms(r117_wait),r117_guard_bad,r117_layout_bad,r51_ms(r117_backpressure));
}
