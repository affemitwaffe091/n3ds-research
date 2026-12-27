
#include <3ds.h>
#include <stdio.h>
#include <sys/stat.h>
static void query(FILE *f,const char *label,u32 addr){
 MemInfo m={0};PageInfo pg={0};Result r=svcQueryMemory(&m,&pg,addr);
 fprintf(f,"%s rc=%08lx state=%lu perm=%lu base=%08lx size=%08lx\n",label,(unsigned long)r,(unsigned long)m.state,(unsigned long)m.perm,(unsigned long)m.base_addr,(unsigned long)m.size);
}
int main(void){
 gfxInitDefault();consoleInit(GFX_BOTTOM,NULL);
 mkdir("sdmc:/3ds/mvd-remote-lab",0777);
 FILE *f=fopen("sdmc:/3ds/mvd-remote-lab/app-access-check.txt","w");
 if(f){
  fprintf(f,"Application mapping check: no MVD service calls, no MMIO reads/writes.\n");
  query(f,"own-code",(u32)(uintptr_t)&main);
  query(f,"module-register-region",0x1ed07000);
  query(f,"physical-address-as-VA",0x10207000);
  fclose(f);
  puts("App access check complete. START: exit");
 }else puts("Could not save result. START: exit");
 while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;gspWaitForVBlank();}
 gfxExit();return 0;
}
