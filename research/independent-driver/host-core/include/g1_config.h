#ifndef G1_CONFIG_H
#define G1_CONFIG_H
#include "g1_idr.h"
/* Linux v6.12 reference layout; Nintendo bus/layout qualification pending. */
enum { G1_PIXELS=6144, G1_MV_BYTES=1024, G1_MC_SYNC_BYTES=32,
 G1_DST_BYTES=G1_PIXELS+G1_MV_BYTES+G1_MC_SYNC_BYTES,
 G1_CABAC_BYTES=3680, G1_POC_BYTES=136, G1_SCALING_BYTES=224,
 G1_AUX_BYTES=G1_CABAC_BYTES+G1_POC_BYTES+G1_SCALING_BYTES };
typedef struct { uint32_t base; size_t bytes; } g1_dma_region;
typedef struct { uint32_t reg[56]; uint64_t valid; } g1_config;
g1_result g1_prepare_aux(void *aux,size_t bytes);
g1_result g1_prepare_stream(const uint8_t *input,size_t length,const g1_idr *idr,
 void *dst,size_t cap,size_t *written);
g1_result g1_generate_config(const g1_idr *idr,size_t stream_bytes,
 g1_dma_region stream,g1_dma_region dst,g1_dma_region aux,g1_config *out);
/* Observed on the 64x64 progressive single-IDR fixture only.
 * Candidate data image for offline comparison; no dispatch qualification. */
g1_result g1_prepare_observed_stream(const uint8_t *input,size_t length,const g1_idr *idr,
 void *dst,size_t cap,size_t *written);
g1_result g1_generate_observed_config(const g1_idr *idr,size_t stream_bytes,
 g1_dma_region stream,g1_dma_region dst,g1_dma_region aux,g1_config *out);
#endif
