/* Isolated short-fixture GPU prediction experiment. All textures are
 * owned until the final GPU fence. No production queue changes. */
#include "r75_motion.h"
#include "r75_pts.h"
#include "r80_groups.h"
static int r80_suite,r80_bins,r80_timed;
static r80_groups r80_order;
static u64 r80_prepare,r80_submit;
static unsigned r80_draws,r80_groups_used;
#include <citro2d.h>
extern const u8 _binary_r75_shbin_start[],_binary_r75_shbin_end[];
extern void C3Di_RenderQueueWaitDone(void);
static C3D_Tex r75_tex[180];
static unsigned r75_keep[36],r75_has[180],r75_save[36],r75_prev[36];
static u16 *r75_orig[36];
static unsigned r75_capture_on,r75_texcount;
static int r78_suite,r78_dump;
static unsigned r78_pass;
static u64 r75_transfer,r75_oraclecopy,r75_geometry,r75_gpu;
static C3D_RenderTarget *r75_rt;
static DVLB_s *r75_bin;
static shaderProgram_s r75_prog;
static int r75_prog_ok,r77_c2d;
static u32 *r75_read;

typedef struct {float x,y,u,v,s,t;} r75_vertex;

static r75_vertex *r75_vertices;
static int r75_capture_pic(unsigned id,const u8 *src,unsigned pitch){
    if(id>=36||pitch!=1024)return 0;
    if(r75_keep[id]){
        if(r75_has[id])return 0;
        if(!C3D_TexInit(&r75_tex[id],1024,256,GPU_RGB565))return 0;
        r75_has[id]=1;r75_texcount++;
        C3D_TexSetFilter(&r75_tex[id],GPU_LINEAR,GPU_LINEAR);
        C3D_TexSetWrap(&r75_tex[id],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
        u64 t=svcGetSystemTick();
        C3D_SyncDisplayTransfer((u32*)src,GX_BUFFER_DIM(1024,224),r75_tex[id].data,
             GX_BUFFER_DIM(1024,224),GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(1)|
             GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB565)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB565));
        C3Di_RenderQueueWaitDone();r75_transfer+=svcGetSystemTick()-t;
    }
    if(r75_save[id]){
        u64 t=svcGetSystemTick();
        r75_orig[id]=malloc(800*224*2);if(!r75_orig[id])return 0;
        if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)src,pitch*224*2)))return 0;
        for(unsigned y=0;y<224;y++)memcpy(r75_orig[id]+y*800,src+y*pitch*2,1600);
        r75_oraclecopy+=svcGetSystemTick()-t;
        if(id==0&&r75_has[0]){
            if(R_FAILED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)r75_tex[0].data,524288)))return 0;
            const u16 *d=r75_tex[0].data;unsigned bad=0;
            for(unsigned y=0;y<224;y++)for(unsigned x=0;x<800;x++){
                unsigned m=(x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);
                unsigned off=((y/8)*128+x/8)*64+m;
                bad+=d[off]!=r75_orig[0][y*800+x];
            }
            app_log("r76 texture identity bad=%u",bad);
            if(bad)return 0;
        }
    }
    return 1;
}
static int r75_eq(r75_key a,r75_key b){return !memcmp(&a,&b,sizeof a);}
static int r75_cmp(const void *va,const void *vb){
    const r75_rect *a=va,*b=vb;
    return ((int)a->k.a-b->k.a)*65536+((int)a->k.b-b->k.b)*256+(int)a->k.w-b->k.w;
}
static float r75_limit(float x,float hi){return x<0.5f?0.5f:x>hi-0.5f?hi-0.5f:x;}
static int r75_setup(void){
    gfxSetScreenFormat(GFX_TOP,GSP_BGR8_OES);
    gfxSetDoubleBuffering(GFX_TOP,true);
    gfxSet3D(false);gfxSetWide(true);
    r77_c2d=C2D_Init(16380);if(!r77_c2d)return 0;
    C2D_Prepare();
    r75_rt=C3D_RenderTargetCreate(240,800,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8);
    r75_read=linearAlloc(240*800*4);
    r75_rects=malloc(R75_MAXRECT*sizeof *r75_rects);
    r75_grid=malloc(480*272*sizeof *r75_grid);
    if(!r75_rt||!r75_read||!r75_rects||!r75_grid)return 0;
    C3D_RenderTargetSetOutput(r75_rt,GFX_TOP,GFX_LEFT,
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
    return 1;
}
static void r75_cleanup(void){
    C3D_FrameSync();C3Di_RenderQueueWaitDone();
    if(r75_rt)C3D_RenderTargetDelete(r75_rt);
    if(r77_c2d)C2D_Fini();
    if(r75_prog_ok)shaderProgramFree(&r75_prog);
    if(r75_bin)DVLB_Free(r75_bin);
    if(r75_read)linearFree(r75_read);
    if(r75_vertices)linearFree(r75_vertices);
    free(r75_rects);free(r75_grid);r75_grid=NULL;
    for(unsigned i=0;i<36;i++){if(r75_has[i])C3D_TexDelete(&r75_tex[i]);free(r75_orig[i]);r75_orig[i]=NULL;r75_has[i]=0;}
}
/* First proof uses the established Citro2D display projection and batcher.
 * Nonoverlapping prediction rectangles: opaque first reference, weighted
 * second reference with alpha. No intermediate reconstructed texture. */
static int r80_draw_list(r75_rect *rect,unsigned n){
    if(!n||n>R80_LIMIT)return 0;
    u64 t=svcGetSystemTick();
    if(r80_bins){
        if(!r80_group(&r80_order,rect,n,r75_has))return 0;
    }else{
        qsort(rect,n,sizeof *rect,r75_cmp);
        for(unsigned i=0;i<n;i++){
            r75_key k=rect[i].k;
            if(k.a>=36||k.b>=36||!r75_has[k.a]||!r75_has[k.b])return 0;
        }
    }
    u64 now=svcGetSystemTick();
    r80_prepare+=now-t;t=now;
    if(!C3D_FrameBegin(0))return 0;
    C2D_TargetClear(r75_rt,C2D_Color32(0,0,0,255));
    C2D_SceneBegin(r75_rt);C2D_ViewReset();
    unsigned draws=0,groups=0,prev=180;int ok=1;
    for(unsigned l=0;l<2&&ok;l++){
        prev=180;
        unsigned count=r80_bins?r80_order.count[l]:n;
        for(unsigned i=0;i<count;i++){
            r75_rect *r=rect+(r80_bins?r80_order.order[l][i]:i);
            if(l&&r->k.w==64)continue;
            unsigned ref=l?r->k.b:r->k.a;
            float x=r->x*800.0f/480.0f,y=r->y*224.0f/272.0f;
            float right=(r->x+r->w)*800.0f/480.0f,bottom=(r->y+r->h)*224.0f/272.0f;
            float dx=r->k.dx[l]*(800.0f/7680.0f),dy=r->k.dy[l]*(224.0f/4352.0f);
            float a=r->k.dx[l]?r75_limit(x+dx,800):x,b=r->k.dx[l]?r75_limit(right+dx,800):right;
            float c=r->k.dy[l]?r75_limit(y+dy,224):y,d=r->k.dy[l]?r75_limit(bottom+dy,224):bottom;
            Tex3DS_SubTexture sub={1,1,a/1024,1-c/256,b/1024,1-d/256};
            C2D_Image img={&r75_tex[ref],&sub};C2D_ImageTint tint;
            if(l)C2D_AlphaImageTint(&tint,(64-r->k.w)/64.0f);
            if(!C2D_DrawImageAt(img,x/2,y+8,0.5f+l*0.01f,l?&tint:NULL,(right-x)/2,bottom-y)){ok=0;break;}
            draws++;if(prev!=ref){groups++;prev=ref;}
        }
        C2D_Flush();
    }
    C3D_FrameEnd(0);
    r80_submit+=svcGetSystemTick()-t;
    if(r81_defer)r81_pending=1;
    else C3Di_RenderQueueWaitDone();
    r75_gpu+=svcGetSystemTick()-t;
    r80_draws+=draws;r80_groups_used+=groups;
    if(r80_timed)return ok;
    app_log("r75 draw rectangles=%u groups=%u draws=%u gpu_ms=%.3f hardware_gpu_ms=%.3f pass=%d",n,groups,draws,r63_ms(svcGetSystemTick()-t),C3D_GetDrawingTime(),ok);
    if(!ok)return 0;
    C3D_SyncDisplayTransfer(r75_rt->frameBuf.colorBuf,GX_BUFFER_DIM(240,800),r75_read,
         GX_BUFFER_DIM(240,800),GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8));
    C3Di_RenderQueueWaitDone();
    return R_SUCCEEDED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)r75_read,240*800*4));
}
static int r75_draw(unsigned n){return r80_draw_list(r75_rects,n);}
static int r75_rgb(unsigned x,unsigned y,unsigned c){
    u32 v=r75_read[x*240+239-(y+8)];
    return (v>>(24-8*c))&255;
}
static int r75_chan(u16 v,unsigned c){
    unsigned k=c==0?v>>11:c==1?(v>>5)&63:v&31;return c==1?(k*255+31)/63:(k*255+15)/31;
}
static int r75_compare(unsigned id,int identity){
    u16 *orig=r75_orig[id],*repeat=r75_orig[r75_prev[id]];
    if(!orig)return 0;
    double se=0,base=0;unsigned max=0;
    for(unsigned y=0;y<224;y++)for(unsigned x=0;x<800;x++)for(unsigned c=0;c<3;c++){
        int o=r75_chan(orig[y*800+x],c),d=r75_rgb(x,y,c)-o;
        unsigned a=abs(d);if(a>max)max=a;se+=(double)d*d;
        if(repeat){int b=r75_chan(repeat[y*800+x],c)-o;base+=(double)b*b;}
    }
    app_log("r75 quality id=%u identity=%d mse=%.4f repeat_mse=%.4f max=%u",id,identity,se/(800*224*3),base/(800*224*3),max);
    if(identity){
        double err[8]={0};
        unsigned n=0;
        for(unsigned y=0;y<224;y+=4)for(unsigned x=0;x<800;x+=4){
            n+=3;
            for(unsigned k=0;k<8;k++)for(unsigned c=0;c<3;c++){
                unsigned xx=k&1?799-x:x,yy=k&2?223-y:y;
                int d=r75_rgb(xx,yy,k&4?2-c:c)-r75_chan(orig[y*800+x],c);
                err[k]+=(double)d*d;
            }
        }
        app_log("r76 identity errors %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f samples=%08lx/%04x",
           err[0]/n,err[1]/n,err[2]/n,err[3]/n,err[4]/n,err[5]/n,err[6]/n,err[7]/n,r75_read[400*240+120],orig[112*800+400]);
        if(r80_suite)return se/(800*224*3)<16;
        FILE *g=fopen(DIR "/r76-identity-gpu.raw","wb");if(g){fwrite(r75_read,4,240*800,g);fclose(g);}
        g=fopen(DIR "/r76-identity-orig.raw","wb");if(g){fwrite(orig,2,800*224,g);fclose(g);}
        return se/(800*224*3)<16;
    }
    if(r78_suite&&!r78_dump)return 1;
    char path[128];
    if(r78_suite)snprintf(path,sizeof path,DIR "/r79-%u-%02u-gpu.raw",r78_pass,id);
    else snprintf(path,sizeof path,DIR "/r75-%02u-gpu.raw",id);
    FILE *f=fopen(path,"wb");if(!f)return 0;
    int ok=fwrite(r75_read,4,240*800,f)==240*800;if(fclose(f))ok=0;
    snprintf(path,sizeof path,DIR "/r75-%02u-orig.raw",id);f=fopen(path,"wb");if(!f)return 0;
    ok=ok&&fwrite(orig,2,800*224,f)==800*224;if(fclose(f))ok=0;
    snprintf(path,sizeof path,DIR "/r75-%02u-repeat.raw",id);f=fopen(path,"wb");if(!f)return 0;
    ok=ok&&repeat&&fwrite(repeat,2,800*224,f)==800*224;if(fclose(f))ok=0;return ok;
}
/* Run the candidate first because the reference qsort mutates the input.
 * Compare the entire rotated 800x240 target, including letterbox and alpha. */
static int r80_check(unsigned id,unsigned n){
    const size_t size=240u*800u*sizeof(u32);
    r80_bins=1;
    if(!r75_draw(n)||!r75_compare(id,0))return 0;
    u32 *copy=malloc(size);
    if(!copy)return 0;
    memcpy(copy,r75_read,size);
    r80_bins=0;
    int ok=r75_draw(n);
    unsigned bad=0;
    if(ok)for(unsigned j=0;j<240u*800u;j++)bad+=copy[j]!=r75_read[j];
    free(copy);
    app_log("r80 check id=%u pixels=192000 bad=%u ok=%d",id,bad,ok&&!bad);
    return ok&&!bad;
}
static int r75_render(unsigned id){
    u64 t=svcGetSystemTick();unsigned n=0;
    if(r78_mode){
        n=r78_nrect;
        if(!n||r78_native+r78_complex!=8160)return 0;
        if(r78_mode==1){
            unsigned bad=0,covered=0;
            for(unsigned i=0;i<n;i++){
                r75_rect *r=&r75_rects[i];
                if(r->x+r->w>480||r->y+r->h>272||!r->w||!r->h)return 0;
                for(unsigned y=r->y;y<r->y+r->h;y++)for(unsigned x=r->x;x<r->x+r->w;x++){
                    r75_key *k=&r75_grid[y*480+x];
                    bad+=!r75_eq(*k,r->k);k->a=255;covered++;
                }
            }
            for(unsigned i=0;i<480*272;i++)bad+=r75_grid[i].a!=255;
            app_log("r78 coverage id=%u cells=%u bad=%u",id,covered,bad);
            if(bad||covered!=130560)return 0;
        }
        if(r80_suite)return r80_timed?r75_draw(n):r80_check(id,n);
        app_log("r78 geometry id=%u rectangles=%u native=%u complex=%u keys=%u",id,n,r78_native,r78_complex,r78_keys);
        return r75_draw(n)&&r75_compare(id,0);
    }
    for(unsigned i=0;i<480*272;i++)if(r75_grid[i].a>=36)return 0;
    for(unsigned y=0;y<272;y++)for(unsigned x=0;x<480;x++){
        r75_key k=r75_grid[y*480+x];if(k.a==255)continue;
        if(k.a>=36||k.b>=36||n>=R75_MAXRECT)return 0;
        unsigned w=1,h=1;
        while(x+w<480&&r75_eq(k,r75_grid[y*480+x+w]))w++;
        while(y+h<272){
            unsigned j=0;while(j<w&&r75_eq(k,r75_grid[(y+h)*480+x+j]))j++;
            if(j!=w)break;
            h++;
        }
        r75_rects[n++]=(r75_rect){k,x,y,w,h};
        for(unsigned a=0;a<h;a++)for(unsigned b=0;b<w;b++)r75_grid[(y+a)*480+x+b].a=255;
    }
    r75_geometry+=svcGetSystemTick()-t;
    app_log("r75 geometry id=%u raw=130560 merged=%u intra=%u clamp=%u merge_ms=%.3f",
        id,n,r75_intra,r75_clamp,r63_ms(svcGetSystemTick()-t));
    return r75_draw(n)&&r75_compare(id,0);
}
