#include <3ds.h>
#include <stdio.h>
#include <sys/stat.h>
#include <string.h>
#include "gpu.h"
#define SIZE 18366464u
#define REPORT_SIZE 12088u
static void run(void){
 u8*a=linearMemAlign(SIZE,4096);if(!a){puts("18 MiB linear allocation failed");return;}
 memset(a,0,SIZE);Result rc=GSPGPU_FlushDataCache(a,SIZE);
 if(R_FAILED(rc)){printf("Initial cache flush failed: %08lx\n",(unsigned long)rc);linearFree(a);return;}
 Handle h=0;srvSetBlockingPolicy(false);rc=srvGetServiceHandle(&h,"g1:lab");srvSetBlockingPolicy(true);
 if(R_FAILED(rc)){printf("Service unavailable %08lx\n",(unsigned long)rc);linearFree(a);return;}
 u32*p=getThreadCommandBuffer();p[0]=IPC_MakeHeader(25,1,2);p[1]=SIZE;p[2]=IPC_Desc_Buffer(SIZE,IPC_BUFFER_RW);p[3]=(u32)(uintptr_t)a;
 rc=svcSendSyncRequest(h);
 if(R_FAILED(rc)||p[0]!=IPC_MakeHeader(25,2,2)||p[1]){printf("Mapping preflight failed: %08lx %08lx %08lx\n",(unsigned long)rc,(unsigned long)p[0],(unsigned long)p[1]);svcCloseHandle(h);linearFree(a);return;}
 printf("Mapped arena physical base %08lx\n",(unsigned long)p[2]);
 puts("Running fixed fixtures. Do not exit while active.");
 p=getThreadCommandBuffer();p[0]=IPC_MakeHeader(24,1,2);p[1]=SIZE;p[2]=IPC_Desc_Buffer(SIZE,IPC_BUFFER_RW);p[3]=(u32)(uintptr_t)a;
 rc=svcSendSyncRequest(h);
 if(R_FAILED(rc)){printf("Ambiguous transport %08lx; retain arena, reboot.\n",(unsigned long)rc);for(;;)svcSleepThread(1000000000LL);}
 if(p[0]!=IPC_MakeHeader(24,2,2)){puts("Unexpected reply; retain arena, reboot.");for(;;)svcSleepThread(1000000000LL);}
 if(p[1]||p[2]!=64){puts("No qualified decode result");svcCloseHandle(h);linearFree(a);return;}
 printf("Mapped arena result %lu stage %lu\n",(unsigned long)p[1],(unsigned long)p[2]);
 mkdir("sdmc:/3ds/mvd-remote-lab",0777);
 FILE*f=fopen("sdmc:/3ds/mvd-remote-lab/directgpu-v4-decode.bin","wb");
 if(f){
  for(u32 off=0;off<REPORT_SIZE;off+=192){
   p=getThreadCommandBuffer();p[0]=IPC_MakeHeader(23,1,0);p[1]=off;rc=svcSendSyncRequest(h);
   if(R_FAILED(rc)||p[0]!=IPC_MakeHeader(23,49,0)||p[1]){puts("Report export failed");break;}
   size_t n=REPORT_SIZE-off;if(n>192)n=192;u8 copy[192];memcpy(copy,p+2,n);if(fwrite(copy,1,n,f)!=n)break;
  }
  fclose(f);
 }
 svcCloseHandle(h);
 FILE*log=fopen("sdmc:/3ds/mvd-remote-lab/directgpu-v4.txt","w");
 if(log&&C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)){
  u8*frame=a+14704640u;
  GSPGPU_InvalidateDataCache(frame,3655712);
  probe(frame,log,400,224);
  C3D_Fini();fclose(log);
 }
 linearFree(a);puts("Complete. START exits.");
}
int main(void){gfxInitDefault();consoleInit(GFX_BOTTOM,NULL);puts("Independent 1080p G1 lab\nA: run verified fixed streams\nSTART: exit");
 while(aptMainLoop()){hidScanInput();u32 k=hidKeysDown();if(k&KEY_START)break;if(k&KEY_A)run();gspWaitForVBlank();}gfxExit();return 0;}
