
#include <3ds.h>
#include <stdio.h>
#include <sys/stat.h>
int main(void){
 gfxInitDefault();consoleInit(GFX_BOTTOM,NULL);
 mkdir("sdmc:/3ds/mvd-remote-lab",0777);
 FILE *f=fopen("sdmc:/3ds/mvd-remote-lab/app-capability-check.txt","w");
 if(f){
  const u32 base=0x1ed07000;
  MemInfo m={0};PageInfo pg={0};Result r=svcQueryMemory(&m,&pg,base);
  fprintf(f,"Mapping rc=%08lx state=%lu perm=%lu base=%08lx size=%lu\n",(unsigned long)r,(unsigned long)m.state,(unsigned long)m.perm,(unsigned long)m.base_addr,(unsigned long)m.size);
  fflush(f);
  if(R_SUCCEEDED(r)&&m.state==MEMSTATE_IO&&(m.perm&MEMPERM_READ)&&m.base_addr==base&&m.size>=4096){
   static const unsigned offsets[]={0,0xc8,0xd8,0xe4,0x18c,0x190};
   volatile const u32 *regs=(volatile const u32*)(uintptr_t)base;
   for(unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++){
    u32 a=regs[offsets[i]/4],b=regs[offsets[i]/4];
    fprintf(f,"%03x %08lx %08lx\n",offsets[i],(unsigned long)a,(unsigned long)b);fflush(f);
   }
   puts("Capability reads completed. START: exit");
  }else puts("Mapping guard rejected. START: exit");
  fclose(f);
 }else puts("Cannot save result. START: exit");
 while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;gspWaitForVBlank();}
 gfxExit();return 0;
}
