#pragma once
#include "gpu.h"
typedef struct {
 Vertex *v,*screen_v;
 u16 *ix,*vram_ix;u32 *out;unsigned n;
 Vertex *chunks[16];
 C3D_Tex y,y2,uv,rgb;
 C3D_RenderTarget *rt,*screen;
 DVLB_s *bin;shaderProgram_s pg;
 unsigned invariant_ready;
} renderer;
static int vram_copy_checked(void*dst,const void*src,unsigned n,void*scratch){
 if(!dst||!src||!scratch||n%16||osConvertVirtToPhys(dst)<0x18000000||osConvertVirtToPhys(dst)+n>0x18600000)return 0;
 C3D_SyncTextureCopy((u32*)src,GX_BUFFER_DIM(1,0),(u32*)dst,GX_BUFFER_DIM(1,0),n,8);C3Di_RenderQueueWaitDone();
 C3D_SyncTextureCopy((u32*)dst,GX_BUFFER_DIM(1,0),(u32*)scratch,GX_BUFFER_DIM(1,0),n,8);C3Di_RenderQueueWaitDone();
 return R_SUCCEEDED(GSPGPU_InvalidateDataCache(scratch,n))&&!memcmp(src,scratch,n);
}
static int renderer_init(renderer*r,int verify){
 memset(r,0,sizeof *r);
 if(!(STRIP==40||STRIP==80||STRIP==200||STRIP==400)||width%STRIP)return 0;
 emit_locked=1;
 if(!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))return 0;
 r->v=linearAlloc(STRIP*224*2*sizeof(Vertex));


 if(verify)r->out=linearAlloc(width*240*4);
 if(!r->v||(verify&&!r->out))return 0;
 r->n=mesh(r->v,width,224);
 if(!descriptors(r->v,r->n))return 0;
 r->n/=2;split/=2;
 if(R_FAILED(GSPGPU_FlushDataCache(r->v,r->n*sizeof(Vertex))))return 0;
 printf("GS rect %u bytes %u\n",r->n/2,r->n*sizeof(Vertex));
 r->screen=C3D_RenderTargetCreate(240,width,GPU_RB_RGBA8,-1);
 if(!r->screen)return 0;
 C3D_RenderTargetSetOutput(r->screen,GFX_TOP,GFX_LEFT,GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
 printf("VRAM free before mesh %lu\n",(unsigned long)vramSpaceFree());
 void*scratch=linearAlloc(8192*sizeof(Vertex));if(!scratch)return 0;
 if(R_FAILED(GSPGPU_FlushDataCache(scratch,8192*sizeof(Vertex))))return 0;
 for(unsigned start=0;start<r->n;start+=8192){
  unsigned n=r->n-start;if(n>8192)n=8192;
  unsigned j=start/8192;if(j>=16)return 0;
  r->chunks[j]=vramAlloc(n*sizeof(Vertex));
  if(!vram_copy_checked(r->chunks[j],r->v+start,n*sizeof(Vertex),scratch))return 0;
 }
 linearFree(scratch);
 linearFree(r->v);r->v=NULL;r->ix=NULL;
 printf("VRAM mesh verified, free %lu\n",(unsigned long)vramSpaceFree());
 const u8 *bs=emit_vertices==4?_binary_map4_shbin_start:_binary_map_shbin_start;
 const u8 *be=emit_vertices==4?_binary_map4_shbin_end:_binary_map_shbin_end;
 printf("Shader emit %u bytes %lu\n",emit_vertices,(unsigned long)(be-bs));
 r->bin=DVLB_ParseFile((u32*)bs,be-bs);
 return r->bin&&R_SUCCEEDED(shaderProgramInit(&r->pg))&&R_SUCCEEDED(shaderProgramSetVsh(&r->pg,&r->bin->DVLE[0]))&&R_SUCCEEDED(shaderProgramSetGsh(&r->pg,&r->bin->DVLE[1],4));
}
static void render_state(renderer*r,unsigned w,unsigned h){
 C3D_BindProgram(&r->pg);C3D_AttrInfo*ai=C3D_GetAttrInfo();AttrInfo_Init(ai);
 for(int i=0;i<4;i++)AttrInfo_AddLoader(ai,i,GPU_SHORT,4);
 C3D_SetViewport(0,0,w,h);C3D_CullFace(GPU_CULL_NONE);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
 C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
}
typedef struct {u64 convert,lcd,oracle;u32 max_error;u64 error_sum;
 u64 submit,fence,flush_ticks;u32 flush_bytes,flush_calls,list_bytes,list_calls,list_flags;
} draw_result;
static unsigned scoped_flush,frame_count;
static draw_result *meter;
static int meter_error;
extern Result __real_GSPGPU_FlushDataCache(const void*,u32);
extern Result __real_GX_ProcessCommandList(u32*,u32,u8);
Result __wrap_GSPGPU_FlushDataCache(const void*p,u32 n){
 u64 t=svcGetSystemTick();Result rc=__real_GSPGPU_FlushDataCache(p,n);
 if(meter){meter->flush_ticks+=svcGetSystemTick()-t;meter->flush_bytes+=n;meter->flush_calls++;if(R_FAILED(rc))meter_error=1;}
 return rc;
}
Result __wrap_GX_ProcessCommandList(u32*p,u32 n,u8 flags){
 if(meter){meter->list_bytes+=n;meter->list_calls++;meter->list_flags|=flags;}
 Result rc=__real_GX_ProcessCommandList(p,n,flags);
 if(meter&&R_FAILED(rc))meter_error=1;
 return rc;
}
static int draw_picture(renderer*r,u8*frame,int verify,draw_result*q){
 u64 t=svcGetSystemTick();
 meter=q;meter_error=0;

 if(!C3D_FrameBegin(0))return 0;
 if(!C3D_FrameDrawOn(r->screen))return 0;
 C3D_RenderTargetClear(r->screen,C3D_CLEAR_COLOR,0,0);
 // Candidate retains immutable shader/attribute/TEV state, but target
 // viewport, scissor and all texture addresses are refreshed every draw.
 int refresh=scoped_flush!=2||!r->invariant_ready;
 if(refresh)render_state(r,256,PAD);else C3D_SetViewport(0,0,256,PAD);
 C3D_SetScissor(GPU_SCISSOR_NORMAL,0,0,240,width);

 if(refresh){env(3);r->invariant_ready=1;}
 for(unsigned x=0;x<width;x+=STRIP){
  unsigned off=x*(1920*4)/width;
  C3D_SetViewport(0,width-STRIP-x,256,PAD);
  C3D_SetScissor(GPU_SCISSOR_NORMAL,0,0,240,width);
  alias(&r->y,frame+off,1024,512);alias(&r->y2,frame+HALF+off,1024,512);
  alias(&r->uv,frame+1920*1088+off,1024,512);
  C3D_TexBind(0,&r->y);C3D_TexBind(1,&r->uv);
  for(unsigned start=0;start<r->n;){
  if(start==split)C3D_TexBind(0,&r->y2);
  unsigned end=(start/8192+1)*8192;
  if(end>r->n)end=r->n;
  if(start<split&&end>split)end=split;
  C3D_BufInfo cfg;BufInfo_Init(&cfg);
  if(BufInfo_Add(&cfg,r->chunks[start/8192]+start%8192,32,4,0x3210)<0)return 0;
  C3D_SetBufInfo(&cfg);C3D_DrawArrays(GPU_GEOMETRY_PRIM,0,(end-start)/2);
  start=end;
 }
 }
 u64 sub=svcGetSystemTick();
 C3D_FrameEnd(scoped_flush?GX_CMDLIST_FLUSH:0);
 u64 fence=svcGetSystemTick();q->submit=fence-sub;
 C3Di_RenderQueueWaitDone();
 u64 done=svcGetSystemTick();q->fence=done-fence;q->convert=done-t;
 meter=NULL;
 if(meter_error||!q->list_calls)return 0;
 if(verify){
  t=svcGetSystemTick();
  C3D_SyncDisplayTransfer(r->screen->frameBuf.colorBuf,GX_BUFFER_DIM(240,width),r->out,GX_BUFFER_DIM(240,width),GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8));
  C3Di_RenderQueueWaitDone();
  if(R_FAILED(GSPGPU_InvalidateDataCache(r->out,240*width*4))||R_FAILED(GSPGPU_InvalidateDataCache(frame,sets[0].framesize)))return 0;
  static int orient=-1;
  int best=-1;u64 bestsum=~0ull;u32 bestmax=0;
  for(int f=0;f<4;f++){
   if(orient>=0&&f!=orient)continue;
   u64 error_sum=0;u32 max_error=0;
   for(unsigned j=0;j<224;j++)for(unsigned i=0;i<width;i++){
   unsigned X=samplex(i,width),Y=sampley(j);
   int yy=frame[noff(X+1,Y)],u=frame[1920*1088+noff(X,Y/2)],v=frame[1920*1088+noff(X,Y/2)+1];
   int l=298*(yy-16);unsigned rgb[3]={clip((l+409*(v-128)+128)>>8),clip((l-100*(u-128)-208*(v-128)+128)>>8),clip((l+516*(u-128)+128)>>8)};
   unsigned col=231-j,row=i; if(f&1)col=239-col;if(f&2)row=width-1-row; unsigned pix=r->out[row*240+col];
   for(unsigned k=0;k<3;k++){unsigned e=abs((int)((pix>>(24-8*k))&255)-(int)rgb[k]);error_sum+=e;if(e>max_error)max_error=e;}
  }
   if(error_sum<bestsum){best=f;bestsum=error_sum;bestmax=max_error;}
  }
  if(orient<0&&!frame_count++){orient=best;printf("Direct screen orientation %d max %lu\n",orient,(unsigned long)bestmax);}
  q->max_error=bestmax;q->error_sum=bestsum;
  q->oracle=svcGetSystemTick()-t;
  if(q->max_error>8)return 0;
 }
 return 1;
}
static void renderer_destroy(renderer*r){
 C3Di_RenderQueueWaitDone();C3D_RenderTargetDelete(r->screen);C3D_Fini();
 shaderProgramFree(&r->pg);DVLB_Free(r->bin);
 for(unsigned i=0;i<16;i++)if(r->chunks[i])vramFree(r->chunks[i]);
 if(r->vram_ix)vramFree(r->vram_ix);
 if(r->out)linearFree(r->out);
}
