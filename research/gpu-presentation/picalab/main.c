#include <3ds.h>
#include <citro3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include "template_shbin.h"

#define ROOT "sdmc:/3ds/picalab/"
#define SIZE 64
#define MAGIC 0x31434c50u
#define BATCH 0x32434c50u
#define COPY 0x33434c50u
#define CELLS 1024
#define MAXVERT (CELLS*6)
extern void C3Di_RenderQueueWaitDone(void);
static float inputs[CELLS][4];
static u32 count=1;
typedef struct { u32 magic,id,ncode,ndesc,repeats; float input[4]; } Job;
typedef struct { float pos[4], input[4]; } Vertex;
static u32 code[512], desc[128];
static DVLB_s *metas[2];
static DVLP_s originals[2];
static u32 codes[2][512],descs[2][128];
static shaderProgram_s programs[2];
static int active=-1;
static Vertex *vbo;
static u32 *pixels;
static C3D_RenderTarget *rt;
static const float pos[3][4]={{-1,-1,-0.5,1},{3,-1,-0.5,1},{-1,3,-0.5,1}};
static bool valid(const Job *j) {
 if((j->magic!=MAGIC && j->magic!=BATCH) || !j->id || j->ncode<3 || j->ncode>512 ||
    !j->ndesc || j->ndesc>128 || !j->repeats || j->repeats>32) return false;
 for(u32 n=0;n<count;n++) for(int k=0;k<4;k++) if(!isfinite(inputs[n][k]) || fabsf(inputs[n][k])>65536) return false;
 if(code[0]!=0x4c000000u || (desc[0]&0x1fffu)!=0x36fu) return false;
 u32 color_mask=0;
 for(u32 i=0;i<j->ncode;i++) {
   u32 op=code[i]>>26;
   if(op==0x22) { if(i!=j->ncode-1) return false; continue; }
   if(op==0x21) continue; /* NOP */
   /* Bounded, straight-line arithmetic only. No indirect addressing or jumps. */
   if(!((op<=0x0f && op!=0x07) || op==0x13)) return false;
   if(((code[i]>>19)&3)!=0 || (code[i]&127)>=j->ndesc) return false;
   u32 dst=(code[i]>>21)&31;
   if(i && dst==0) return false;
   if(dst>1 && dst<16) return false;
   if(dst==1) {u32 m=desc[code[i]&127]&15;if(color_mask&m)return false;color_mask|=m;}
   u32 s1=(code[i]>>12)&127,s2=(code[i]>>7)&31;
   if((s1>1 && s1<16)||s1>=32||(s2>1 && s2<16))return false;
 }
 return color_mask==15 && code[j->ncode-1]==0x88000000u;
}
static void status(u32 id,const char *state,double ms,u32 center) {
 FILE *f=fopen(ROOT "status.tmp","w");
 if(!f)return;
 fprintf(f,"{\"id\":%lu,\"state\":\"%s\",\"wall_ms\":%.4f,\"center_raw\":\"%08lx\"}\n",(unsigned long)id,state,ms,(unsigned long)center);
 fclose(f); remove(ROOT "status.json"); rename(ROOT "status.tmp",ROOT "status.json");
}
static void copy_probe(const Job *j) {
 /* Fixed 16-byte copy, 16-byte source gap, 64 KiB output; never user addresses. */
 const u32 n=4096,srcbytes=n*32,dstbytes=n*16;
 u8 *src=linearAlloc(srcbytes),*dst=linearAlloc(dstbytes+64);
 if(!src||!dst){if(src)linearFree(src);if(dst)linearFree(dst);status(j->id,"alloc_failed",0,0);return;}
 for(u32 i=0;i<srcbytes;i++)src[i]=(u8)((i*13u)^(i>>8)^(i>>3));
 memset(dst,0xa5,dstbytes+64);
 GSPGPU_FlushDataCache(src,srcbytes);GSPGPU_FlushDataCache(dst,dstbytes+64);
 u64 t=svcGetSystemTick();
 C3D_SyncTextureCopy((u32*)(src+16),GX_BUFFER_DIM(1,1),(u32*)dst,GX_BUFFER_DIM(1,0),dstbytes,12);
 C3Di_RenderQueueWaitDone();
 double ms=(svcGetSystemTick()-t)*1000.0/SYSCLOCK_ARM11;
 GSPGPU_InvalidateDataCache(dst,dstbytes+64);
 u32 bad=0;for(u32 i=0;i<dstbytes;i++)bad+=dst[i]!=src[(i/16)*32+16+i%16];
 for(u32 i=0;i<64;i++)bad+=dst[dstbytes+i]!=0xa5;
 linearFree(src);linearFree(dst);status(j->id,bad?"copy_mismatch":"copy_ok",ms,bad);
}
#include "hwprobe.h"
static void run(void) {
 FILE *f=fopen(ROOT "request.bin","rb");
 if(!f) return;
 Job j={0};
 bool ok=fread(&j,sizeof j,1,f)==1 && j.ncode<=512 && j.ndesc<=128;
 count=1;memcpy(inputs[0],j.input,16);
 if(ok) ok=fread(code,4,j.ncode,f)==j.ncode && fread(desc,4,j.ndesc,f)==j.ndesc;
 if(ok && j.magic==BATCH)ok=fread(&count,4,1,f)==1 && count>0 && count<=CELLS && fread(inputs,16,count,f)==count;
 if(ok)ok=fgetc(f)==EOF;
 fclose(f);
 /* Consume before execution: a reboot cannot automatically repeat a crashing job. */
 remove(ROOT "request.bin");
 if(ok&&j.magic==HARDWARE&&j.id&&j.ncode==0&&j.ndesc==0&&j.repeats==1&&isfinite(j.input[0])&&j.input[0]>=0&&j.input[0]<=6){status(j.id,"running",0,0);hardware_probe(&j);return;}
 if(ok&&j.magic==COPY&&j.id&&j.ncode==0&&j.ndesc==0&&j.repeats==1){status(j.id,"running",0,0);copy_probe(&j);return;}
 if(!ok||!valid(&j)){status(j.id,"rejected",0,0);return;}
 status(j.id,"running",0,0);
 int next=active<0?0:1-active; shaderProgram_s *prog=&programs[next];
 DVLB_s *meta=metas[next];
 memcpy(codes[next],code,j.ncode*4);memcpy(descs[next],desc,j.ndesc*4);
 meta->DVLP.codeSize=j.ncode; meta->DVLP.codeData=codes[next];
 meta->DVLP.opdescSize=j.ndesc;meta->DVLP.opcdescData=descs[next];
 meta->DVLE[0].mainOffset=0;meta->DVLE[0].endmainOffset=j.ncode;
 if(R_FAILED(shaderProgramInit(prog))){status(j.id,"init_failed",0,0);return;}
 if(R_FAILED(shaderProgramSetVsh(prog,&meta->DVLE[0]))){shaderProgramFree(prog);status(j.id,"shader_failed",0,0);return;}
 C3D_BindProgram(prog);
 if(active>=0)shaderProgramFree(&programs[active]);
 active=next;
 u32 vertices=3;
 if(j.magic==BATCH){
  vertices=count*6;
  for(u32 n=0;n<count;n++){
   float x=-1.0f+(n%32)*0.0625f,y=-1.0f+(n/32)*0.0625f;
   const float xy[6][2]={{0,0},{1,0},{0,1},{1,0},{1,1},{0,1}};
   for(u32 k=0;k<6;k++){Vertex *v=&vbo[n*6+k];v->pos[0]=x+xy[k][0]*0.0625f;v->pos[1]=y+xy[k][1]*0.0625f;v->pos[2]=-.5f;v->pos[3]=1;memcpy(v->input,inputs[n],16);}
  }
 }else for(int i=0;i<3;i++){memcpy(vbo[i].pos,pos[i],16);memcpy(vbo[i].input,j.input,16);}
 GSPGPU_FlushDataCache(vbo,vertices*sizeof(Vertex));
 C3D_AttrInfo *a=C3D_GetAttrInfo();AttrInfo_Init(a);
 AttrInfo_AddLoader(a,0,GPU_FLOAT,4); AttrInfo_AddLoader(a,1,GPU_FLOAT,4);
 C3D_BufInfo *b=C3D_GetBufInfo();BufInfo_Init(b);
 BufInfo_Add(b,vbo,sizeof(Vertex),2,0x10);
 C3D_CullFace(GPU_CULL_NONE);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
 C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
 for(int k=0;k<6;k++)C3D_TexEnvInit(C3D_GetTexEnv(k));
 C3D_TexEnv *e=C3D_GetTexEnv(0);C3D_TexEnvSrc(e,C3D_Both,GPU_PRIMARY_COLOR,0,0);C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
 u64 start=svcGetSystemTick();
 for(u32 i=0;i<j.repeats;i++){
   if(!C3D_FrameBegin(0)){status(j.id,"draw_failed",0,0);return;}
   C3D_RenderTargetClear(rt,C3D_CLEAR_COLOR,0x00000000,0);
   C3D_FrameDrawOn(rt);
   C3D_DrawArrays(GPU_TRIANGLES,0,vertices);
   C3D_FrameEnd(0);
   C3Di_RenderQueueWaitDone();
 }
 C3Di_RenderQueueWaitDone();
 double ms=(svcGetSystemTick()-start)*1000.0/SYSCLOCK_ARM11;
 C3D_SyncDisplayTransfer((u32*)rt->frameBuf.colorBuf,GX_BUFFER_DIM(SIZE,SIZE),pixels,GX_BUFFER_DIM(SIZE,SIZE),
   GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(0)|GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
 GSPGPU_InvalidateDataCache(pixels,SIZE*SIZE*4);
 f=fopen(ROOT "pixels.tmp","wb");
 if(!f){status(j.id,"readback_failed",ms,0);return;}
 size_t written=fwrite(pixels,4,SIZE*SIZE,f); int closed=fclose(f);
 if(written!=SIZE*SIZE||closed){status(j.id,"readback_failed",ms,0);return;}
 remove(ROOT "pixels.bin");
 if(rename(ROOT "pixels.tmp",ROOT "pixels.bin")){status(j.id,"readback_failed",ms,0);return;}
 status(j.id,"done",ms,pixels[SIZE*SIZE/2+SIZE/2]);
 printf("Job %lu: %.2f ms\n",(unsigned long)j.id,ms);
}
int main(void){
 gfxInitDefault();consoleInit(GFX_BOTTOM,NULL);
 mkdir("sdmc:/3ds",0777);mkdir(ROOT,0777);
 printf("PICA Lab v0.5\nSTART: exit\nRemote SD mailbox ready\n");
 /* Stale request is never run automatically at startup. */
 remove(ROOT "request.bin");
 status(0,"initializing",0,0);
 if(!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))return 1;
 for(int i=0;i<2;i++){metas[i]=DVLB_ParseFile((u32*)template_shbin,template_shbin_size);if(metas[i])originals[i]=metas[i]->DVLP;}
 rt=C3D_RenderTargetCreate(SIZE,SIZE,GPU_RB_RGBA8,-1);
 vbo=linearAlloc(MAXVERT*sizeof(Vertex));pixels=linearAlloc(SIZE*SIZE*4);
 if(!metas[0]||!metas[1]||!rt||!vbo||!pixels){status(0,"init_failed",0,0);return 1;}
 status(0,"ready",0,0);
 while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;run();gspWaitForVBlank();}
 C3D_FrameSync();
 if(active>=0)shaderProgramFree(&programs[active]);
 for(int i=0;i<2;i++){metas[i]->DVLP=originals[i];DVLB_Free(metas[i]);}
 hwcleanup();C3D_RenderTargetDelete(rt);linearFree(vbo);linearFree(pixels);
 C3D_Fini();gfxExit();return 0;
}
