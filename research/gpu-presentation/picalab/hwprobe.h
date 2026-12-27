/* Fixed, bounded hardware probes; no remote pointer or register injection. */
#include "aux_shbin.h"
#include "rawgeo_shbin.h"
#define HARDWARE 0x34434c50u
static DVLB_s *hb[3];
static shaderProgram_s hp[3];
static bool hpready[3];
static C3D_ProcTex pt;
static C3D_ProcTexLut pt_map,pt_noise;
static C3D_ProcTexColorLut pt_clr;
static u32 expected[CELLS];

static bool hwprogram(int i) {
 if(hpready[i])return true;
 hb[i]=DVLB_ParseFile((u32*)(i?rawgeo_shbin:aux_shbin),i?rawgeo_shbin_size:aux_shbin_size);
 if(!hb[i]||hb[i]->numDVLE!=(i?2:1))return false;
 if(R_FAILED(shaderProgramInit(&hp[i])))return false;
 if(R_FAILED(shaderProgramSetVsh(&hp[i],&hb[i]->DVLE[0])))return false;
 if(i==1&&R_FAILED(shaderProgramSetGsh(&hp[i],&hb[i]->DVLE[1],2)))return false;
 hpready[i]=true;return true;
}
static void hwcleanup(void) {
 for(int i=0;i<3;i++)if(hpready[i]){shaderProgramFree(&hp[i]);DVLB_Free(hb[i]);}
}
static u32 rgba(u32 r,u32 g,u32 b,u32 a){return (r<<24)|(g<<16)|(b<<8)|a;}
static void quad(u32 n,float u,float v,float z,float w) {
 float x=-1.0f+(n%32)*0.0625f,y=-1.0f+(n/32)*0.0625f;
 const float xy[6][2]={{0,0},{1,0},{0,1},{1,0},{1,1},{0,1}};
 for(u32 k=0;k<6;k++){
  Vertex *p=&vbo[n*6+k];p->pos[0]=x+xy[k][0]*0.0625f;p->pos[1]=y+xy[k][1]*0.0625f;p->pos[2]=-.5f;p->pos[3]=1;
  p->input[0]=u;p->input[1]=v;p->input[2]=z;p->input[3]=w;
 }
}
static void hardware_probe(const Job *j) {
 u32 mode=(u32)j->input[0];
 int pg=mode==2?1:mode==5?2:0;
 if(mode>6||!hwprogram(pg)){status(j->id,"hw_init_failed",0,0);return;}
 C3D_BindProgram(&hp[pg]);
 C3D_AttrInfo *a=C3D_GetAttrInfo();AttrInfo_Init(a);
 C3D_BufInfo *b=C3D_GetBufInfo();BufInfo_Init(b);
 C3D_CullFace(GPU_CULL_NONE);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
 C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
 for(int k=0;k<6;k++)C3D_TexEnvInit(C3D_GetTexEnv(k));
 C3D_TexEnv *e=C3D_GetTexEnv(0);
 C3D_TexEnvSrc(e,C3D_Both,GPU_PRIMARY_COLOR,0,0);C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
 void *raw=NULL,*positions=NULL;C3D_Tex tex;bool tex_live=false;
 u32 verts=CELLS*6;
 if(mode==2||mode==5) {
  /* Eight vec4 byte attributes, exact 32-byte stride. Independent position
     buffer, one vertex per source tile; geometry expands into two triangles. */
  u32 copies=mode==2?1:6;
  raw=linearAlloc(CELLS*32*copies);positions=linearAlloc(CELLS*16*copies);
  if(!raw||!positions){if(raw)linearFree(raw);if(positions)linearFree(positions);status(j->id,"alloc_failed",0,0);return;}
  for(u32 n=0;n<CELLS;n++){
   const float xy[6][2]={{0,0},{1,0},{0,1},{1,0},{1,1},{0,1}};
   for(u32 c=0;c<copies;c++){
    u8 *p=(u8*)raw+(n*copies+c)*32;
    for(u32 k=0;k<32;k++)p[k]=(u8)((n*17u+k*13u)^(n>>3)^(k*7u));
    float *q=(float*)positions+(n*copies+c)*4;q[0]=-1+(n%32+xy[c][0])*.0625f;q[1]=-1+(n/32+xy[c][1])*.0625f;q[2]=-.5f;q[3]=1;
    expected[n]=rgba(p[18],p[22],p[20],p[21]);
   }
  }
  GSPGPU_FlushDataCache(raw,CELLS*32*copies);GSPGPU_FlushDataCache(positions,CELLS*16*copies);
  AttrInfo_AddLoader(a,0,GPU_FLOAT,4);for(int i=1;i<=8;i++)AttrInfo_AddLoader(a,i,GPU_UNSIGNED_BYTE,4);
  BufInfo_Add(b,positions,16,1,0);BufInfo_Add(b,raw,32,8,0x87654321ull);
  verts=CELLS*copies;
 }else{
  AttrInfo_AddLoader(a,0,GPU_FLOAT,4);AttrInfo_AddLoader(a,1,GPU_FLOAT,4);
  BufInfo_Add(b,vbo,sizeof(Vertex),2,0x10);
  if(mode==0){
   for(u32 n=0;n<CELLS;n++){
    u32 r=(n*17u+(n>>5))&255,g=(n*53u+(n>>3))&255,v=(r+g+1)>>1;
    quad(n,r/256.f,g/256.f,0,1);expected[n]=rgba(v,v,v,255);
   }
   C3D_TexEnvSrc(e,C3D_RGB,GPU_PRIMARY_COLOR,GPU_PRIMARY_COLOR,GPU_CONSTANT);
   C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_ONE_MINUS_SRC_R,GPU_TEVOP_RGB_ONE_MINUS_SRC_G,GPU_TEVOP_RGB_SRC_COLOR);
   C3D_TexEnvFunc(e,C3D_RGB,GPU_INTERPOLATE);C3D_TexEnvColor(e,0x7f7f7f7f);
   e=C3D_GetTexEnv(1);C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,0,0);
   C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_ONE_MINUS_SRC_COLOR,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_COLOR);
   C3D_TexEnvFunc(e,C3D_RGB,GPU_REPLACE);
  }else if(mode==3||mode==4){
   /* 64x64 native-style raw surface, sampled into a 32x32 test grid.
      Each cell requests one exact sample; texture width is independent of MVD. */
   const u32 tw=32,th=mode==3?32:16;
   if(!C3D_TexInit(&tex,tw,th,GPU_RGBA8)){status(j->id,"alloc_failed",0,0);return;}tex_live=true;
   raw=linearAlloc(4096);
   if(!raw){C3D_TexDelete(&tex);status(j->id,"alloc_failed",0,0);return;}
   for(u32 k=0;k<4096;k++)((u8*)raw)[k]=(u8)((k*13u)^(k>>5)^(k>>8));
   GSPGPU_FlushDataCache(raw,4096);
   if(mode==3){memcpy(tex.data,raw,4096);C3D_TexFlush(&tex);}
   else {
    memset(tex.data,0,2048);C3D_TexFlush(&tex);
    C3D_SyncTextureCopy((u32*)((u8*)raw+16),GX_BUFFER_DIM(1,1),(u32*)tex.data,GX_BUFFER_DIM(1,0),2048,12);
    C3Di_RenderQueueWaitDone();
   }
   C3D_TexSetFilter(&tex,GPU_NEAREST,GPU_NEAREST);C3D_TexSetWrap(&tex,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);C3D_TexBind(0,&tex);
   for(u32 n=0;n<CELLS;n++){
    u32 x=(n%16)*4+2,y=((n/16)%16)*4+2,idx=(y/4)*8+x/8,off=idx*32+(y%4)*8+x%8;
    u32 sample=mode==3?off:idx*16+x%8;
    u32 t=sample/4,tile=t/64,m=t%64,mx=0,my=0;
    for(u32 k=0;k<3;k++){mx|=((m>>(k*2))&1)<<k;my|=((m>>(k*2+1))&1)<<k;}
    u32 tx=(tile%(tw/8))*8+mx,ty=(tile/(tw/8))*8+my;
    quad(n,(tx+.5f)/tw,1.f-(ty+.5f)/th,0,1);
    u32 v=((u8*)raw)[off];expected[n]=rgba(v,v,v,255);
   }
   C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,0,0);C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_G,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_COLOR);
  }else{
   /* 128-entry nonmonotone LUT, address at bin centers. */
   float lut[129],noise[129];u32 colors[128];
   for(u32 i=0;i<=128;i++){lut[i]=i/128.f;noise[i]=0;}
   for(u32 i=0;i<128;i++){u32 r=mode==6?i/2:i,g=255-r,bl=(r*17)&255;colors[i]=r|(g<<8)|(bl<<16)|0xff000000;}
   for(u32 n=0;n<CELLS;n++){u32 i=mode==6?n%64:n%128;float u=mode==6?(2*i+1.25f)/128.f:(i+.5f)/128.f;quad(n,u,0,0,1);expected[n]=rgba(i,255-i,(i*17)&255,255);}
   C3D_ProcTexInit(&pt,0,128);
   C3D_ProcTexClamp(&pt,GPU_PT_CLAMP_TO_EDGE,GPU_PT_CLAMP_TO_EDGE);
   C3D_ProcTexCombiner(&pt,false,GPU_PT_U,GPU_PT_U);
   C3D_ProcTexNoiseEnable(&pt,false);C3D_ProcTexFilter(&pt,GPU_PT_NEAREST);
   ProcTexLut_FromArray(&pt_map,lut);ProcTexLut_FromArray(&pt_noise,noise);
   ProcTexColorLut_Write(&pt_clr,colors,0,128);
   C3D_ProcTexLutBind(GPU_LUT_RGBMAP,&pt_map);C3D_ProcTexLutBind(GPU_LUT_NOISE,&pt_noise);
   C3D_ProcTexColorLutBind(&pt_clr);C3D_ProcTexBind(0,&pt);
   C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE3,0,0);C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
  }
  GSPGPU_FlushDataCache(vbo,verts*sizeof(Vertex));
 }
 u64 t=svcGetSystemTick();
 if(!C3D_FrameBegin(0)){status(j->id,"draw_failed",0,0);return;}
 C3D_RenderTargetClear(rt,C3D_CLEAR_COLOR,0,0);C3D_FrameDrawOn(rt);
 C3D_DrawArrays(mode==2?GPU_GEOMETRY_PRIM:GPU_TRIANGLES,0,verts);
 C3D_FrameEnd(0);C3Di_RenderQueueWaitDone();
 double ms=(svcGetSystemTick()-t)*1000.0/SYSCLOCK_ARM11;
 C3D_SyncDisplayTransfer(rt->frameBuf.colorBuf,GX_BUFFER_DIM(64,64),pixels,GX_BUFFER_DIM(64,64),
  GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8));
 C3Di_RenderQueueWaitDone();GSPGPU_InvalidateDataCache(pixels,64*64*4);
 u32 bad=0;
 for(u32 n=0;n<CELLS;n++){u32 x=n%32*2,y=62-n/32*2;
  for(u32 dy=0;dy<2;dy++)for(u32 dx=0;dx<2;dx++)bad+=pixels[(y+dy)*64+x+dx]!=expected[n];
 }
 FILE *f=fopen(ROOT "hw-pixels.bin","wb");if(f){fwrite(pixels,4,4096,f);fclose(f);}
 if(raw)linearFree(raw);
 if(positions)linearFree(positions);
 if(tex_live){C3D_TexBind(0,NULL);C3D_TexDelete(&tex);}
 if(mode==1||mode==6)C3D_ProcTexBind(0,NULL);
 status(j->id,bad?"hw_mismatch":"hw_ok",ms,bad);
}
