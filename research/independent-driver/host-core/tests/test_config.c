#include "g1_config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;} ++checks; } while(0)
int main(void){
 uint8_t input[4096],stream[4096],aux[G1_AUX_BYTES+16];
 FILE *f=fopen("fixtures/v019-idr64.264","rb");assert(f);
 size_t n=fread(input,1,sizeof input,f);fclose(f);
 g1_idr i;CHECK(g1_parse_idr(input,n,&i)==G1_OK);
 CHECK(i.pps_initial_qp==20&&i.slice_qp==17&&i.qp_delta==-3);
 CHECK(i.direct8x8==1&&i.deblock_present==1&&i.nal_ref_idc==3&&i.marking_bits==2);
 CHECK(i.chroma_qp_offset==-2&&i.second_chroma_qp_offset==-2&&i.slice_length==1855);
 memset(stream,0xa5,sizeof stream);size_t written=0;
 CHECK(g1_prepare_stream(input,n,&i,stream,sizeof stream,&written)==G1_OK&&written==1859);
 CHECK(!memcmp(stream,"\0\0\0\1",4)&&!memcmp(stream+4,input+i.slice_offset,i.slice_length));
 for(size_t j=written;j<written+64;j++)CHECK(stream[j]==0);
 CHECK(stream[written+64]==0xa5);
 CHECK(g1_prepare_stream(input,n,&i,stream,written+63,&written)==G1_INVALID);
 CHECK(g1_prepare_stream(input,i.slice_offset+1,&i,stream,sizeof stream,&written)==G1_INVALID);
 memset(aux,0xa5,sizeof aux);
 CHECK(g1_prepare_aux(aux,sizeof aux)==G1_OK);
 CHECK(aux[0]==0x36&&aux[1]==0x02&&aux[2]==0xf1&&aux[3]==0x14);
 for(size_t j=G1_CABAC_BYTES;j<G1_AUX_BYTES;j++)CHECK(aux[j]==0);
 for(size_t j=G1_AUX_BYTES;j<sizeof aux;j++)CHECK(aux[j]==0xa5);
 CHECK(g1_prepare_aux(aux,G1_AUX_BYTES-1)==G1_INVALID);
 g1_dma_region s={0x10000,written+64},d={0x20000,G1_DST_BYTES},a={0x30000,G1_AUX_BYTES};
 g1_config c;
 CHECK(g1_generate_config(&i,written,s,d,a,&c)==G1_OK);
 /* Independent literal golden values from Linux v6.12 field documentation
  * and FFmpeg trace_headers. All populated words checked, no hardware writes. */
 uint32_t expected[56]={0};uint64_t mask=0;
 #define E(off,v) do {expected[(off)/4]=(v);mask|=UINT64_C(1)<<((off)/4);} while(0)
 E(0x08,0xfff80510);E(0x0c,0x000812ff);E(0x10,0x02002001);
 E(0x14,0x00f78000);E(0x18,0xa8000743);E(0x1c,0xa0040000);
 E(0x20,0x50050000);E(0x24,0x00084000);
 for(unsigned off=0x28;off<=0xc4;off+=4)E(off,0);
 E(0x30,0x10000);E(0x34,0x20000);
 for(unsigned off=0x38;off<=0x74;off+=4)E(off,0x20000);
 E(0xa0,0x30000);E(0xa4,0x21800);E(0xc4,0x007fb050);
 E(0xcc,0);E(0xdc,8);
 CHECK(c.valid==mask);
 for(unsigned j=0;j<56;j++){if(c.reg[j]!=expected[j])fprintf(stderr,"reg %02x actual %08x expected %08x\n",j*4,c.reg[j],expected[j]);CHECK(c.reg[j]==expected[j]);}
 CHECK(!(c.valid&2)&&c.reg[1]==0);
 CHECK(g1_generate_config(&i,written,s,(g1_dma_region){d.base,6144},a,&c)==G1_INVALID);
 CHECK(g1_generate_config(&i,written,s,d,(g1_dma_region){a.base,G1_AUX_BYTES-1},&c)==G1_INVALID);
 CHECK(g1_generate_config(&i,written,s,d,(g1_dma_region){d.base,G1_AUX_BYTES},&c)==G1_INVALID);
 CHECK(g1_generate_config(&i,written,(g1_dma_region){s.base+1,s.bytes},d,a,&c)==G1_INVALID);
 CHECK(g1_generate_config(&i,written,s,(g1_dma_region){0xfffffff8,G1_DST_BYTES},a,&c)==G1_INVALID);
 CHECK(g1_generate_config(&i,written-1,s,d,a,&c)==G1_INVALID);
 g1_idr bad=i;bad.pps_initial_qp=52;CHECK(g1_generate_config(&bad,written,s,d,a,&c)==G1_INVALID);
 bad=i;bad.marking_bits=3;CHECK(g1_generate_config(&bad,written,s,d,a,&c)==G1_INVALID);
 bad=i;bad.long_term_reference=1;CHECK(g1_generate_config(&bad,written,s,d,a,&c)==G1_INVALID);
 bad=i;bad.slice_qp=18;bad.qp_delta=-2;CHECK(g1_generate_config(&bad,written,s,d,a,&c)==G1_OK&&c.reg[6]==expected[6]);
 CHECK(g1_generate_config(&i,written,s,d,a,&c)==G1_OK);
 f=fopen("build/v021-config.txt","w");assert(f);
 for(unsigned j=0;j<56;j++)if(c.valid&(UINT64_C(1)<<j))fprintf(f,"%03x %08x\n",j*4,c.reg[j]);
 fclose(f);
 f=fopen("build/v021-aux.bin","wb");assert(f);assert(fwrite(aux,1,G1_AUX_BYTES,f)==G1_AUX_BYTES);fclose(f);
 f=fopen("build/v021-slice.264","wb");assert(f);assert(fwrite(stream,1,written,f)==written);fclose(f);
 printf("%u configuration checks passed (includes byte/word checks); no hardware access.\n",checks);
 return 0;
}
