#include <stdlib.h>
#include <citro3d.h>
#include <math.h>
extern void C3Di_RenderQueueWaitDone(void);
extern const u8 _binary_map_shbin_start[],_binary_map_shbin_end[];
typedef struct {float x,y,z,w,u,v,s,t;} Vertex;
typedef struct {int a,b,c,d;} Coord;
static unsigned noff(int x,int y){return (y/4)*7680+(x/8)*32+(y%4)*8+x%8;}
static void xy(unsigned off,int width,int*x,int*y){
 unsigned t=off/4,k=t/64,m=t%64;
 *x=(k%(width/8))*8;*y=(k/(width/8))*8;
 for(unsigned i=0;i<3;i++){*x+=((m>>(2*i))&1)<<i;*y+=((m>>(2*i+1))&1)<<i;}
}
static Coord coord(int x,int y,int W,int H){
 int X=4*((2*x+1)*480/(2*W))+2,Y=4*((2*y+1)*270/(2*H))+2;
 Coord p;xy(noff(X,Y),1024,&p.a,&p.b);xy(noff(X,Y/2),512,&p.c,&p.d);return p;
}
static Coord sub(Coord a,Coord b){return (Coord){a.a-b.a,a.b-b.b,a.c-b.c,a.d-b.d};}
static int eq(Coord a,Coord b){return a.a==b.a&&a.b==b.b&&a.c==b.c&&a.d==b.d;}
static Coord step(Coord a,Coord d,int i){return (Coord){a.a+d.a*i,a.b+d.b*i,a.c+d.c*i,a.d+d.d*i};}
static Vertex vert(int x,int y,int W,int H,Coord a,Coord dx,Coord dy,float i,float j){
 return (Vertex){-1.f+2.f*x/512.f,1.f-2.f*y/256.f,-.5f,1.f,
 (a.a+.5f+dx.a*i+dy.a*j)/1024.f,1.f-(a.b+.5f+dx.b*i+dy.b*j)/512.f,
 (a.c+.5f+dx.c*i+dy.c*j)/512.f,1.f-(a.d+.5f+dx.d*i+dy.d*j)/512.f};
}
static unsigned mesh(Vertex*v,int W,int H){
 unsigned n=0;
 // 2x2 groups. Split into horizontal pairs if the fourth coordinate is not affine.
 for(int y=0;y<H;y+=2)for(int x=0;x<W;x+=2){
  Coord a=coord(x,y,W,H),dx=sub(coord(x+1,y,W,H),a),dy={0};
  int rows=y+1<H?2:1;
  if(rows==2){dy=sub(coord(x,y+1,W,H),a);if(!eq(coord(x+1,y+1,W,H),step(step(a,dx,1),dy,1)))rows=1;}
  for(int j=0;j<2&&y+j<H;){
   int h=rows==2?2:1;
   a=coord(x,y+j,W,H);dx=sub(coord(x+1,y+j,W,H),a);dy=h==2?sub(coord(x,y+j+1,W,H),a):(Coord){0};
   Vertex q[4]={vert(x,y+j,W,H,a,dx,dy,-.5,-.5),vert(x+2,y+j,W,H,a,dx,dy,1.5,-.5),
    vert(x,y+j+h,W,H,a,dx,dy,-.5,h-.5),vert(x+2,y+j+h,W,H,a,dx,dy,1.5,h-.5)};
   v[n++]=q[0];v[n++]=q[1];v[n++]=q[2];v[n++]=q[3];j+=h;
  }
 }
 return n;
}
static void alias(C3D_Tex*t,void*p,int w,int h){
 memset(t,0,sizeof *t);t->data=p;t->fmt=GPU_RGBA8;t->size=w*h*4;t->width=w;t->height=h;
 C3D_TexSetFilter(t,GPU_NEAREST,GPU_NEAREST);C3D_TexSetWrap(t,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
}
static unsigned clip(int x){return x<0?0:x>255?255:x;}
static void env(int mode){
 for(int i=0;i<6;i++)C3D_TexEnvInit(C3D_GetTexEnv(i));
 C3D_TexEnv*e=C3D_GetTexEnv(0);
 if(mode<3){
  C3D_TexEnvSrc(e,C3D_RGB,mode==0?GPU_TEXTURE0:GPU_TEXTURE1,0,0);
  C3D_TexEnvOpRgb(e,mode==2?GPU_TEVOP_RGB_SRC_R:GPU_TEVOP_RGB_SRC_G,0,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_REPLACE);return;
 }
 C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_CONSTANT,0);C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_G,0,0);
 C3D_TexEnvColor(e,0xff4a4a4a);C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);
 // Contributions scaled to one quarter, with positive complements for green.
 const u32 c[4]={0xff000066,0xff003400,0xff810000,0xff001900};
 const GPU_TEVOP_RGB op[4]={GPU_TEVOP_RGB_SRC_R,GPU_TEVOP_RGB_ONE_MINUS_SRC_R,GPU_TEVOP_RGB_SRC_G,GPU_TEVOP_RGB_ONE_MINUS_SRC_G};
 for(int i=0;i<4;i++){e=C3D_GetTexEnv(i+1);C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE1,GPU_CONSTANT,GPU_PREVIOUS);
 C3D_TexEnvOpRgb(e,op[i],0,0);C3D_TexEnvColor(e,c[i]);C3D_TexEnvFunc(e,C3D_RGB,GPU_MULTIPLY_ADD);}
 e=C3D_GetTexEnv(5);C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_CONSTANT,0);C3D_TexEnvColor(e,0xff452b38);
 C3D_TexEnvFunc(e,C3D_RGB,GPU_SUBTRACT);C3D_TexEnvScale(e,C3D_RGB,GPU_TEVSCALE_4);
}
static int probe(u8*frame,FILE*log,int W,int H){
 const unsigned N=W*H;Vertex*v=linearAlloc(N*2*sizeof *v);u16*ix=linearAlloc(8192*6*sizeof *ix);u32*out=linearAlloc(512*256*4);
 if(!v||!out||!ix){fprintf(log,"alloc failed\n");return 0;}
 u64 t=svcGetSystemTick();unsigned count=mesh(v,W,H);
 GSPGPU_FlushDataCache(v,count*sizeof *v);
 for(unsigned i=0;i<8192;i++){unsigned n=i*4;u16*q=ix+6*i;q[0]=n;q[1]=n+1;q[2]=n+2;q[3]=n+1;q[4]=n+3;q[5]=n+2;}
 GSPGPU_FlushDataCache(ix,8192*6*sizeof *ix);
 fprintf(log,"geometry %dx%d vertices %u ms %.3f\n",W,H,count,(svcGetSystemTick()-t)*1000.0/SYSCLOCK_ARM11);
 C3D_Tex y,uv;alias(&y,frame,1024,512);alias(&uv,frame+1920*1088,512,512);
 C3D_Tex rgbtex;
 if(!C3D_TexInitVRAM(&rgbtex,512,256,GPU_RGBA8))return 0;
 C3D_TexSetFilter(&rgbtex,GPU_NEAREST,GPU_NEAREST);
 C3D_TexSetWrap(&rgbtex,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
 C3D_RenderTarget*rt=C3D_RenderTargetCreateFromTex(&rgbtex,GPU_TEXFACE_2D,0,-1);
 unsigned qualified=1;
 DVLB_s*bin=DVLB_ParseFile((u32*)_binary_map_shbin_start,_binary_map_shbin_end-_binary_map_shbin_start);
 shaderProgram_s pg;
 if(!rt||!bin||R_FAILED(shaderProgramInit(&pg))||R_FAILED(shaderProgramSetVsh(&pg,&bin->DVLE[0])))return 0;
 for(int mode=0;mode<4;mode++){
  double sum=0;for(int rep=0;rep<4;rep++){
   t=svcGetSystemTick();if(!C3D_FrameBegin(0))return 0;
   C3D_FrameDrawOn(rt);C3D_RenderTargetClear(rt,C3D_CLEAR_COLOR,0,0);
   C3D_BindProgram(&pg);C3D_AttrInfo*ai=C3D_GetAttrInfo();AttrInfo_Init(ai);
   AttrInfo_AddLoader(ai,0,GPU_FLOAT,4);AttrInfo_AddLoader(ai,1,GPU_FLOAT,4);
   C3D_BufInfo*bi=C3D_GetBufInfo();BufInfo_Init(bi);if(BufInfo_Add(bi,v,sizeof *v,2,0x10)<0)return 0;
   C3D_SetViewport(0,0,512,256);C3D_CullFace(GPU_CULL_NONE);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
   C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
   C3D_TexBind(0,&y);C3D_TexBind(1,&uv);env(mode);
   for(unsigned start=0;start<count;start+=32768){
    unsigned n=count-start;if(n>32768)n=32768;
    C3D_BufInfo cfg;BufInfo_Init(&cfg);if(BufInfo_Add(&cfg,v+start,sizeof *v,2,0x10)<0)return 0;
    C3D_SetBufInfo(&cfg);C3D_DrawElements(GPU_TRIANGLES,n/4*6,C3D_UNSIGNED_SHORT,ix);
   }
   C3D_FrameEnd(0);C3Di_RenderQueueWaitDone();double ms=(svcGetSystemTick()-t)*1000.0/SYSCLOCK_ARM11;
   fprintf(log,"draw %d %d %.3f\n",mode,rep,ms);sum+=ms;
  }
  C3D_SyncDisplayTransfer(rt->frameBuf.colorBuf,GX_BUFFER_DIM(512,256),out,GX_BUFFER_DIM(512,256),GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8));
  C3Di_RenderQueueWaitDone();GSPGPU_InvalidateDataCache(out,512*256*4);
  unsigned long long best=~0ull;unsigned bestmax=0,bad=0,bestf=0;
  for(unsigned f=0;f<4;f++){
   unsigned long long err=0;unsigned max=0,nerr=0;
   for(int j=0;j<H;j++)for(int i=0;i<W;i++){
    int X=4*((2*i+1)*480/(2*W))+2,Y=4*((2*j+1)*270/(2*H))+2;
    int yy=frame[noff(X,Y)],u=frame[1920*1088+noff(X,Y/2)],vv=frame[1920*1088+noff(X,Y/2)+1];
    unsigned rgb[3];
    if(mode<3){rgb[0]=rgb[1]=rgb[2]=mode==0?yy:mode==1?u:vv;}
    else{int l=298*(yy-16);rgb[0]=clip((l+409*(vv-128)+128)>>8);rgb[1]=clip((l-100*(u-128)-208*(vv-128)+128)>>8);rgb[2]=clip((l+516*(u-128)+128)>>8);}
    unsigned pix=out[(f&2?255-j:j)*512+(f&1?511-i:i)];
    for(int k=0;k<3;k++){unsigned e=abs((int)((pix>>(24-8*k))&255)-(int)rgb[k]);err+=e;if(e>max)max=e;nerr+=e!=0;}
   }
   if(err<best){best=err;bestmax=max;bad=nerr;bestf=f;}
  }
  if(mode<3){
 unsigned seen=0;
 for(int j=0;j<H;j++)for(int i=0;i<W;i++){
  int X=4*((2*i+1)*480/(2*W))+2,Y=4*((2*j+1)*270/(2*H))+2;
  unsigned expected=mode==0?frame[noff(X,Y)]:frame[1920*1088+noff(X,Y/2)+(mode==2)];
  unsigned actual=out[(bestf&2?255-j:j)*512+(bestf&1?511-i:i)]>>24;
  if(actual!=expected&&seen++<12)fprintf(log,"err %d %d %d got %u expected %u\n",mode,i,j,actual,expected);
 }
 }
 if((mode<3&&bad)||(mode==3&&bestmax>8))qualified=0;
 fprintf(log,"oracle mode %d mean %.5f max %u bad %u orient %u drawmean %.3f\n",mode,best/(3.0*N),bestmax,bad,bestf,sum/4);fflush(log);
 }
 C3Di_RenderQueueWaitDone();
 if(qualified){
  // Separate actual LCD-output pass, with correct physical 240x400 orientation.
  C3D_RenderTarget*screen=C3D_RenderTargetCreate(240,400,GPU_RB_RGBA8,-1);
  if(screen){
   C3D_RenderTargetSetOutput(screen,GFX_TOP,GFX_LEFT,GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
   Vertex q[4]={{.x=1.f-16.f/240,.y=-1,.z=-.5,.w=1,.u=0,.v=1},
   {.x=1.f-16.f/240,.y=1,.z=-.5,.w=1,.u=400.f/512,.v=1},
   {.x=-1.f+16.f/240,.y=-1,.z=-.5,.w=1,.u=0,.v=1-224.f/256},
   {.x=-1.f+16.f/240,.y=1,.z=-.5,.w=1,.u=400.f/512,.v=1-224.f/256}};
   memcpy(v,q,sizeof q);GSPGPU_FlushDataCache(v,sizeof q);
   t=svcGetSystemTick();
   if(C3D_FrameBegin(0)){
    C3D_FrameDrawOn(screen);C3D_RenderTargetClear(screen,C3D_CLEAR_COLOR,0,0);
    C3D_BindProgram(&pg);C3D_AttrInfo*ai=C3D_GetAttrInfo();AttrInfo_Init(ai);
    AttrInfo_AddLoader(ai,0,GPU_FLOAT,4);AttrInfo_AddLoader(ai,1,GPU_FLOAT,4);
    C3D_BufInfo cfg;BufInfo_Init(&cfg);BufInfo_Add(&cfg,v,sizeof *v,2,0x10);C3D_SetBufInfo(&cfg);
    C3D_SetViewport(0,0,240,400);C3D_TexBind(0,&rgbtex);
    for(int j=0;j<6;j++)C3D_TexEnvInit(C3D_GetTexEnv(j));
    C3D_TexEnvSrc(C3D_GetTexEnv(0),C3D_Both,GPU_TEXTURE0,0,0);
    C3D_TexEnvFunc(C3D_GetTexEnv(0),C3D_Both,GPU_REPLACE);
    C3D_DrawArrays(GPU_TRIANGLE_STRIP,0,4);C3D_FrameEnd(0);C3Di_RenderQueueWaitDone();
    fprintf(log,"LCD submit/fence %.4f ms\n",(svcGetSystemTick()-t)*1000.0/SYSCLOCK_ARM11);
   }
   C3D_RenderTargetDelete(screen);
  }
 }
 C3D_RenderTargetDelete(rt);C3D_TexDelete(&rgbtex);
 // program remains bound until C3D_Fini in caller; do not destroy while bound.
 linearFree(v);linearFree(ix);linearFree(out);return 1;
}
