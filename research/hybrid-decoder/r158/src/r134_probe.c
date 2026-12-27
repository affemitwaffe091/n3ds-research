/* Offscreen ordinary PICA vertex-only experiment. Not used by shipping
 * player. First simple attribute/identity oracle must pass before motion
 * or alpha cases. All buffers owned until completed queue fence. */
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "r134_rect.h"
extern const u8 _binary_r134_rect_shbin_start[],_binary_r134_rect_shbin_end[];
extern void C3Di_RenderQueueWaitDone(void);
extern void app_log(const char *fmt,...);
enum {RW=800,RH=224,TW=1024,TH=256,MAXRECT=1024,MAXVERT=MAXRECT*8};
typedef struct {unsigned first,rects,ref,pass;} r134_batch;
typedef struct {
    C3D_RenderTarget *ref_target,*test_target;
    C3D_Tex tex[2];unsigned tex_n;
    DVLB_s *bin;shaderProgram_s program;int program_ok;
    r134_vertex *vert;uint16_t *idx;
    uint32_t *ref,*test;
    r134_batch batch[4];unsigned n_batch,n_vert;
    u64 ref_ticks,test_ticks,pack_ticks;
} probe;
static unsigned morton(unsigned x,unsigned y){
    return (x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);
}
static int fill_tex(C3D_Tex *t,unsigned p){
    uint16_t *dst=t->data;
    for(unsigned y=0;y<TH;y++)for(unsigned x=0;x<TW;x++){
        unsigned a=x<RW?x:RW-1,b=y<RH?y:RH-1;
        unsigned r=((a>>3)+3*(b>>3)+p*11)&31;
        unsigned g=((a>>2)+(b>>2)*5+p*17)&63;
        unsigned c=((a>>4)+7*(b>>2)+p*7)&31;
        unsigned index=((y/8)*(TW/8)+(x/8))*64+morton(x,y);
        dst[index]=(r<<11)|(g<<5)|c;
    }
    return R_SUCCEEDED(GSPGPU_FlushDataCache(dst,TW*TH*2));
}
static int read_target(C3D_RenderTarget *rt,uint32_t *p){
    C3Di_RenderQueueWaitDone();
    C3D_SyncDisplayTransfer(rt->frameBuf.colorBuf,GX_BUFFER_DIM(RW,RH),p,GX_BUFFER_DIM(RW,RH),
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8));
    C3Di_RenderQueueWaitDone();
    return R_SUCCEEDED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE,(u32)p,RW*RH*4));
}
static float lim(float a,float b){return a<.5f?.5f:a>b-.5f?b-.5f:a;}
static int reference(probe *p,const r75_rect *r,unsigned n){
    u64 start=svcGetSystemTick();
    C2D_Prepare();
    if(!C3D_FrameBegin(0))return 0;
    C2D_TargetClear(p->ref_target,C2D_Color32(0,0,0,255));
    C2D_SceneBegin(p->ref_target);C2D_ViewReset();
    int ok=1;
    for(unsigned l=0;l<2&&ok;l++){
        for(unsigned ref=0;ref<2&&ok;ref++)for(unsigned i=0;i<n&&ok;i++){
            const r75_rect *q=r+i;
            if((l?q->k.b:q->k.a)!=ref||(l&&q->k.w==64)||q->y>=270)continue;
            float a=q->x,b=q->x+q->w,c=q->y,d=q->y+q->h;if(d>270)d=270;
            float u0=a*800.f/480,u1=b*800.f/480,v0=c*224.f/272,v1=d*224.f/272;
            float dx=q->k.dx[l]*(800.f/7680),dy=q->k.dy[l]*(224.f/4352);
            float aa=q->k.dx[l]?lim(u0+dx,800):u0,bb=q->k.dx[l]?lim(u1+dx,800):u1;
            float cc=q->k.dy[l]?lim(v0+dy,224):v0,dd=q->k.dy[l]?lim(v1+dy,224):v1;
            Tex3DS_SubTexture sub={1,1,aa/1024,1-cc/256,bb/1024,1-dd/256};
            C2D_Image img={&p->tex[ref],&sub};C2D_ImageTint tint;
            if(l)C2D_AlphaImageTint(&tint,(64-q->k.w)/64.f);
            ok=C2D_DrawImageAt(img,a*RW/480,c*RH/270,0.5f+l*.01f,l?&tint:NULL,(b-a)*RW/480,(d-c)*RH/270);
        }
        C2D_Flush();
    }
    C3D_FrameEnd(0);C3Di_RenderQueueWaitDone();
    p->ref_ticks=svcGetSystemTick()-start;
    return ok&&read_target(p->ref_target,p->ref);
}
static int candidate_pack(probe *p,const r75_rect *r,unsigned n){
    if(!n||n>MAXRECT)return 0;
    p->n_batch=p->n_vert=0;
    for(unsigned l=0;l<2;l++)for(unsigned ref=0;ref<2;ref++){
        r134_batch b={p->n_vert,0,ref,l};
        for(unsigned i=0;i<n;i++){
            const r75_rect *q=r+i;
            if(q->k.a>=2||q->k.b>=2)return 0;
            if((l?q->k.b:q->k.a)!=ref)continue;
            r134_vertex v[4];int got=r134_rect_pack(q,l,v);
            if(got<0)return 0;
            if(got){
                if(p->n_vert+4>MAXVERT)return 0;
                memcpy(p->vert+p->n_vert,v,sizeof v);p->n_vert+=4;b.rects++;
            }
        }
        if(b.rects){if(p->n_batch>=4)return 0;p->batch[p->n_batch++]=b;}
    }
    return p->n_batch&&R_SUCCEEDED(GSPGPU_FlushDataCache(p->vert,p->n_vert*sizeof *p->vert));
}
static int candidate(probe *p,const r75_rect *r,unsigned n){
    u64 start=svcGetSystemTick();
    if(!candidate_pack(p,r,n))return 0;
    p->pack_ticks=svcGetSystemTick()-start;
    C3D_AttrInfo ai;AttrInfo_Init(&ai);
    if(AttrInfo_AddLoader(&ai,0,GPU_SHORT,4)<0||AttrInfo_AddLoader(&ai,1,GPU_SHORT,4)<0)return 0;
    C3D_BufInfo bi[4];
    for(unsigned j=0;j<p->n_batch;j++){
        r134_batch *b=&p->batch[j];BufInfo_Init(&bi[j]);
        if(b->first+b->rects*4>p->n_vert||b->rects>MAXRECT||
           BufInfo_Add(&bi[j],p->vert+b->first,sizeof *p->vert,2,0x10)<0)return 0;
    }
    if(!C3D_FrameBegin(0))return 0;
    C2D_TargetClear(p->test_target,C2D_Color32(0,0,0,255));
    if(!C3D_FrameDrawOn(p->test_target)){C3D_FrameEnd(0);return 0;}
    C3D_BindProgram(&p->program);C3D_SetAttrInfo(&ai);C3D_SetViewport(0,0,RW,RH);
    C3D_CullFace(GPU_CULL_NONE);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_ALL);
    C3D_AlphaTest(false,GPU_ALWAYS,0);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
    for(unsigned i=0;i<6;i++)C3D_TexEnvInit(C3D_GetTexEnv(i));
    C3D_TexEnv *e=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0);C3D_TexEnvFunc(e,C3D_Both,GPU_MODULATE);
    for(unsigned j=0;j<p->n_batch;j++){
        r134_batch *b=&p->batch[j];
        C3D_TexBind(0,&p->tex[b->ref]);C3D_SetBufInfo(&bi[j]);
        C3D_DrawElements(GPU_TRIANGLES,b->rects*6,C3D_UNSIGNED_SHORT,p->idx);
    }
    C3D_FrameEnd(0);C3Di_RenderQueueWaitDone();
    p->test_ticks=svcGetSystemTick()-start;
    return read_target(p->test_target,p->test);
}
static int compare(probe *p,unsigned id){
    unsigned mismatch=0,maxerr=0,first=~0u;
    for(unsigned i=0;i<RW*RH;i++){
        uint32_t a=p->ref[i],b=p->test[i];
        if(a!=b){
            if(first==~0u)first=i;
            mismatch++;
            for(unsigned k=0;k<4;k++){
                unsigned e=abs((int)((a>>(8*k))&255)-(int)((b>>(8*k))&255));if(e>maxerr)maxerr=e;
            }
        }
    }
    app_log("r134 isolated oracle case=%u pixels=%u mismatches=%u max_component=%u first=%u vertices=%u batches=%u ref_ms=%.3f test_ms=%.3f pack_ms=%.3f",
        id,RW*RH,mismatch,maxerr,first,p->n_vert,p->n_batch,p->ref_ticks*1000.0/SYSCLOCK_ARM11,p->test_ticks*1000.0/SYSCLOCK_ARM11,p->pack_ticks*1000.0/SYSCLOCK_ARM11);
    return mismatch==0;
}
int r134_probe_run(void){
    if(!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))return 0;
    int c2d=C2D_Init(2048),ok=0;probe p={0};
    r75_rect *q=NULL;
    if(!c2d)goto out;
    p.ref_target=C3D_RenderTargetCreate(RW,RH,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8);
    p.test_target=C3D_RenderTargetCreate(RW,RH,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8);
    p.vert=linearAlloc(MAXVERT*sizeof *p.vert);p.idx=linearAlloc(MAXRECT*6*sizeof *p.idx);
    p.ref=linearAlloc(RW*RH*4);p.test=linearAlloc(RW*RH*4);
    if(!p.ref_target||!p.test_target||!p.vert||!p.idx||!p.ref||!p.test||!r134_indices(p.idx,MAXRECT)||
       R_FAILED(GSPGPU_FlushDataCache(p.idx,MAXRECT*6*sizeof *p.idx)))goto out;
    for(unsigned j=0;j<2;j++){
        if(!C3D_TexInit(&p.tex[j],TW,TH,GPU_RGB565))goto out;
        p.tex_n++;C3D_TexSetFilter(&p.tex[j],GPU_LINEAR,GPU_LINEAR);
        C3D_TexSetWrap(&p.tex[j],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
        if(!fill_tex(&p.tex[j],j))goto out;
    }
    p.bin=DVLB_ParseFile((u32*)_binary_r134_rect_shbin_start,_binary_r134_rect_shbin_end-_binary_r134_rect_shbin_start);
    if(!p.bin||p.bin->numDVLE!=1)goto out;
    shaderProgramInit(&p.program);p.program_ok=1;
    if(R_FAILED(shaderProgramSetVsh(&p.program,&p.bin->DVLE[0])))goto out;
    r75_rect identity={.k={.a=0,.b=0,.w=64},.w=480,.h=272};
    if(!reference(&p,&identity,1)||!candidate(&p,&identity,1)||!compare(&p,0))goto out;
    q=calloc(MAXRECT,sizeof *q);if(!q)goto out;
    for(unsigned y=0;y<3;y++)for(unsigned x=0;x<4;x++){
        unsigned i=y*4+x;q[i]=(r75_rect){.k={.a=i&1,.b=(i+1)&1,.w=64},
            .x=x*120,.y=y*90,.w=120,.h=y==2?92:90};
        q[i].k.dx[0]=(int16_t)(x==0?-17:x==3?35:(int)i*11-42);
        q[i].k.dy[0]=(int16_t)(y==0?-9:y==2?21:(int)i*7-20);
    }
    if(!reference(&p,q,12)||!candidate(&p,q,12)||!compare(&p,1))goto out;
    static const unsigned w[]={0,1,16,32,63,64};
    for(unsigned i=0;i<12;i++){
        q[i].k.w=w[i%6];q[i].k.dx[1]=(int16_t)(i%3?-q[i].k.dx[0]:0);
        q[i].k.dy[1]=(int16_t)(i%2?-q[i].k.dy[0]:0);
    }
    if(!reference(&p,q,12)||!candidate(&p,q,12)||!compare(&p,2))goto out;
    for(unsigned y=0;y<32;y++)for(unsigned x=0;x<32;x++){
        unsigned i=y*32+x,a=x*480/32,b=(x+1)*480/32,c=y*270/32,d=(y+1)*270/32;
        q[i]=(r75_rect){.k={.a=i&1,.b=(i+1)&1,.w=w[i%6]},
            .x=a,.y=c,.w=b-a,.h=d-c};
        q[i].k.dx[0]=(int16_t)((int)(i%47)-21);
        q[i].k.dy[0]=(int16_t)((int)(i%31)-14);
        q[i].k.dx[1]=(int16_t)(-q[i].k.dx[0]);q[i].k.dy[1]=(int16_t)(-q[i].k.dy[0]);
    }
    if(!reference(&p,q,MAXRECT)||!candidate(&p,q,MAXRECT)||!compare(&p,3))goto out;
    ok=1;
out:
    free(q);
    C3Di_RenderQueueWaitDone();
    /* Citro3D 1.7.1 preserves its current program pointer across Fini/Init.
       Its next BindProgram dereferences the old program's vertex instance.
       Restore C2D's own still-live stable shader before freeing our
       stack-owned custom program (including all early oracle failures).
       No additional draw or queue ownership change. */
    if(c2d&&p.program_ok){
        C2D_Prepare();
        C3Di_RenderQueueWaitDone();
    }
    if(p.program_ok)shaderProgramFree(&p.program);
    if(p.bin)DVLB_Free(p.bin);
    while(p.tex_n)C3D_TexDelete(&p.tex[--p.tex_n]);
    if(p.ref_target)C3D_RenderTargetDelete(p.ref_target);
    if(p.test_target)C3D_RenderTargetDelete(p.test_target);
    if(p.vert)linearFree(p.vert);
    if(p.idx)linearFree(p.idx);
    if(p.ref)linearFree(p.ref);
    if(p.test)linearFree(p.test);
    if(c2d)C2D_Fini();
    C3D_Fini();
    app_log("r134 isolated probe pass=%d",ok);
    return ok;
}
