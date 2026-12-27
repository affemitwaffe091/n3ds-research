#include "g1_config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Host-only command-line backend. Fake device addresses are deliberately
 * isolated here. No hardware library, MMIO, service call, or decode result. */
int main(int argc,char **argv){
 if(argc!=2&&argc!=3){fprintf(stderr,"usage: %s annexb-fixture [observed]\n",argv[0]);return 2;}
 int observed=argc==3&&!strcmp(argv[2],"observed");if(argc==3&&!observed)return 2;
 uint8_t input[131073];FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 size_t n=fread(input,1,sizeof input,f);int bad=ferror(f);fclose(f);
 g1_idr idr;
 if(bad||g1_parse_idr(input,n,&idr)!=G1_OK)return 3;
 size_t cap=idr.slice_length+4+64,written=0;
 uint8_t *stream=malloc(cap);uint8_t aux[G1_AUX_BYTES];g1_config c;
 if(!stream)return 4;
 if((observed?g1_prepare_observed_stream:g1_prepare_stream)(input,n,&idr,stream,cap,&written)!=G1_OK||
    g1_prepare_aux(aux,sizeof aux)!=G1_OK||
    (observed?g1_generate_observed_config:g1_generate_config)(&idr,written,(g1_dma_region){0x10000,cap},
      (g1_dma_region){0x40000,G1_DST_BYTES},(g1_dma_region){0x50000,sizeof aux},&c)!=G1_OK){free(stream);return 5;}
 printf("PPS QP=%d; slice QP=%d; stream=%zu; destination=%d; auxiliary=%d\n",
 idr.pps_initial_qp,idr.slice_qp,written,G1_DST_BYTES,G1_AUX_BYTES);
 for(unsigned j=0;j<56;j++)if(c.valid&(UINT64_C(1)<<j))printf("%03x %08x\n",j*4,c.reg[j]);
 puts("Prepared only; synthetic addresses, no hardware start, no decoded output.");
 free(stream);return 0;
}
