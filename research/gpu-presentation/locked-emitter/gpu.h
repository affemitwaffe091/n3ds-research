#include <stdlib.h>
#include <citro3d.h>
#include <math.h>
extern void C3Di_RenderQueueWaitDone(void);
extern const u8 _binary_map_shbin_start[],_binary_map_shbin_end[];
extern const u8 _binary_map4_shbin_start[],_binary_map4_shbin_end[];
static unsigned emit_vertices=6,emit_locked=0;
typedef struct {short x,y,z,w,u,v,s,t;} Vertex;
typedef struct {int a,b,c,d;} Coord;
static unsigned noff(int x,int y){return (y/4)*7680+(x/8)*32+(y%4)*8+x%8;}
static void xy(unsigned off,int width,int*x,int*y){
 unsigned t=off/2,k=t/64,m=t%64;
 *x=(k%(width/8))*8;*y=(k/(width/8))*8;
 for(unsigned i=0;i<3;i++){*x+=((m>>(2*i))&1)<<i;*y+=((m>>(2*i+1))&1)<<i;}
}
static unsigned width=800;
#ifndef STRIP
static unsigned strip_width=80;
#define STRIP strip_width
#else
_Static_assert(STRIP%40==0 && 400%STRIP==0,"invalid strip");
#endif
#define PAD (STRIP<=40?64:STRIP<=80?128:STRIP<=200?256:512)
#define HALF (1920*540)
static int samplex(int x,int W){return 2*((2*x+1)*960/(2*W));}
static int sampley(int y){return (2*y+1)*1080/448;}
static Coord coord(int x,int y,int W,int H){
 int X=samplex(x,W),Y=sampley(y);
 Coord p;xy(noff(X,Y)-(y>=112?HALF:0),1024,&p.a,&p.b);xy(noff(X,Y/2),1024,&p.c,&p.d);return p;
}
static Coord sub(Coord a,Coord b){return (Coord){a.a-b.a,a.b-b.b,a.c-b.c,a.d-b.d};}
static int eq(Coord a,Coord b){return a.a==b.a&&a.b==b.b&&a.c==b.c&&a.d==b.d;}
static Coord step(Coord a,Coord d,int i){return (Coord){a.a+d.a*i,a.b+d.b*i,a.c+d.c*i,a.d+d.d*i};}
static Vertex vert(int x,int y,int W,int H,Coord a,Coord dx,Coord dy,float i,float j){
 return (Vertex){-2048+16*(232-y),-2048+4096*(STRIP-x)/PAD,-1024,2048,
 2*(a.a+.5f+dx.a*i+dy.a*j),2048-4*(a.b+.5f+dx.b*i+dy.b*j),
 2*(a.c+.5f+dx.c*i+dy.c*j),2048-4*(a.d+.5f+dx.d*i+dy.d*j)};
}
static unsigned split;
static int descriptors(Vertex *v,unsigned n){
 for(unsigned k=0;k<n;k+=4){
  Vertex a=v[k],b=v[k+1],c=v[k+2],d=v[k+3];
  if(a.x!=b.x||a.y!=c.y||d.x!=c.x||d.y!=b.y)return 0;
  Vertex p={a.x,a.y,c.x-a.x,b.y-a.y,a.u,a.v,a.s,a.t};
  Vertex q={b.u-a.u,b.v-a.v,b.s-a.s,b.t-a.t,c.u-a.u,c.v-a.v,c.s-a.s,c.t-a.t};
  if(a.u+q.x+q.u!=d.u||a.v+q.y+q.v!=d.v||a.s+q.z+q.s!=d.s||a.t+q.w+q.t!=d.t)return 0;
  v[k/2]=p;v[k/2+1]=q;
 }
 return 1;
}
static unsigned mesh(Vertex*v,int W,int H){
 unsigned n=0;
 // 2x2 groups. Split into horizontal pairs if the fourth coordinate is not affine.
 for(int y=0;y<H;y+=2)for(int x=0;x<STRIP;x+=2){
  if(y==112&&!x)split=n;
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
 memset(t,0,sizeof *t);t->data=p;t->fmt=GPU_LA8;t->size=w*h*4;t->width=w;t->height=h;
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
 const GPU_TEVOP_RGB op[4]={GPU_TEVOP_RGB_SRC_R,GPU_TEVOP_RGB_ONE_MINUS_SRC_R,GPU_TEVOP_RGB_SRC_ALPHA,GPU_TEVOP_RGB_ONE_MINUS_SRC_ALPHA};
 for(int i=0;i<4;i++){e=C3D_GetTexEnv(i+1);C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE1,GPU_CONSTANT,GPU_PREVIOUS);
 C3D_TexEnvOpRgb(e,op[i],0,0);C3D_TexEnvColor(e,c[i]);C3D_TexEnvFunc(e,C3D_RGB,GPU_MULTIPLY_ADD);}
 e=C3D_GetTexEnv(5);C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_CONSTANT,0);C3D_TexEnvColor(e,0xff452b38);
 C3D_TexEnvFunc(e,C3D_RGB,GPU_SUBTRACT);C3D_TexEnvScale(e,C3D_RGB,GPU_TEVSCALE_4);
}
