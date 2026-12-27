// SPDX-License-Identifier: GPL-2.0
/* Derived from Linux v6.12 hantro_g1_h264_dec.c (Rockchip/Google);
 * see reference/ for complete upstream notices. No MMIO or dispatch. */
#include "g1_config.h"
#include <string.h>
#define BIT(n) (UINT32_C(1) << (n))
#include "../reference/hantro_g1_regs.h"
#include "g1_cabac.inc"
_Static_assert(sizeof h264_cabac_table==G1_CABAC_BYTES,"CABAC table size");
static int valid_idr(const g1_idr *i){
 return i&&i->width==64&&i->height==64&&i->profile==100&&i->refs==1&&
 i->cabac==1&&i->frame_num==0&&i->frame_num_bits>=4&&i->frame_num_bits<=16&&
 i->pps_id<=255&&i->idr_id<=65535&&i->marking_bits==2&&
 i->nal_ref_idc>=1&&i->nal_ref_idc<=3&&!i->long_term_reference&&
 i->direct8x8<=1&&i->deblock_present<=1&&i->transform8x8<=1&&
 i->pps_initial_qp>=0&&i->pps_initial_qp<=51&&i->slice_qp>=0&&i->slice_qp<=51&&
 i->qp_delta==i->slice_qp-i->pps_initial_qp&&
 i->chroma_qp_offset>=-12&&i->chroma_qp_offset<=12&&
 i->second_chroma_qp_offset>=-12&&i->second_chroma_qp_offset<=12&&
 i->slice_length>=8&&i->slice_length<=131072;
}
g1_result g1_prepare_aux(void *aux,size_t bytes){
 if(!aux||bytes<G1_AUX_BYTES)return G1_INVALID;
 uint8_t *p=aux;
 memset(p,0,G1_AUX_BYTES);
 /* Linux stores host little-endian u32 words; encode explicitly. */
 for(size_t j=0;j<sizeof h264_cabac_table/4;j++){
  uint32_t w=h264_cabac_table[j];
  for(unsigned k=0;k<4;k++)p[4*j+k]=(uint8_t)(w>>(8*k));
 }
 /* Empty IDR DPB and current POC zero; scaling-list enable is off. */
 return G1_OK;
}
static g1_result stream_prefix(const uint8_t *input,size_t length,const g1_idr *i,
 void *dst,size_t cap,size_t *written,unsigned prefix){
 if(!valid_idr(i)||!input||!dst||!written||i->slice_offset>=length||
 i->slice_length>length-i->slice_offset||cap<i->slice_length+prefix+64||
 (input[i->slice_offset]&31)!=5)return G1_INVALID;
 uint8_t *p=dst;
 memset(p,0,prefix);p[prefix-1]=1;
 memcpy(p+prefix,input+i->slice_offset,i->slice_length);
 memset(p+prefix+i->slice_length,0,64);
 *written=prefix+i->slice_length;return G1_OK;
}
g1_result g1_prepare_stream(const uint8_t *input,size_t length,const g1_idr *i,
 void *dst,size_t cap,size_t *written){return stream_prefix(input,length,i,dst,cap,written,4);}
g1_result g1_prepare_observed_stream(const uint8_t *input,size_t length,const g1_idr *i,
 void *dst,size_t cap,size_t *written){return stream_prefix(input,length,i,dst,cap,written,3);}
static int region(g1_dma_region r,size_t need){
 return r.base&&!(r.base&7u)&&r.bytes>=need&&r.bytes<=UINT32_MAX-r.base;
}
static int apart(g1_dma_region a,g1_dma_region b){
 return (uint64_t)a.base+a.bytes<=b.base||(uint64_t)b.base+b.bytes<=a.base;
}
static void put(g1_config *c,unsigned off,uint32_t val){
 c->reg[off/4]=val;c->valid|=UINT64_C(1)<<(off/4);
}
static g1_result generate(const g1_idr *i,size_t n,g1_dma_region s,
 g1_dma_region d,g1_dma_region a,g1_config *out,int observed){
 if(!out||!valid_idr(i)||n!=i->slice_length+(observed?3u:4u)||
 !region(s,n+64)||!region(d,G1_DST_BYTES)||!region(a,G1_AUX_BYTES)||
 !apart(s,d)||!apart(s,a)||!apart(d,a))return G1_INVALID;
 g1_config c={0};
 put(&c,G1_REG_DEC_CTRL0,G1_REG_DEC_CTRL0_DEC_AXI_AUTO|G1_REG_DEC_CTRL0_PICORD_COUNT_E|
 G1_REG_DEC_CTRL0_WRITE_MVS_E|G1_REG_DEC_CTRL0_PIC_TOPFIELD_E);
 put(&c,G1_REG_DEC_CTRL1,G1_REG_DEC_CTRL1_PIC_MB_WIDTH(4u)|G1_REG_DEC_CTRL1_PIC_MB_HEIGHT_P(4u)|G1_REG_DEC_CTRL1_REF_FRAMES(i->refs));
 put(&c,G1_REG_DEC_CTRL2,G1_REG_DEC_CTRL2_CH_QP_OFFSET((uint32_t)i->chroma_qp_offset)|
 G1_REG_DEC_CTRL2_CH_QP_OFFSET2((uint32_t)i->second_chroma_qp_offset));
 put(&c,G1_REG_DEC_CTRL3,G1_REG_DEC_CTRL3_START_CODE_E|G1_REG_DEC_CTRL3_INIT_QP((uint32_t)i->pps_initial_qp)|
 G1_REG_DEC_CTRL3_STREAM_LEN((uint32_t)n));
 put(&c,G1_REG_DEC_CTRL4,G1_REG_DEC_CTRL4_CABAC_E|G1_REG_DEC_CTRL4_FRAMENUM_LEN(i->frame_num_bits)|
 (i->direct8x8?G1_REG_DEC_CTRL4_DIR_8X8_INFER_E:0));
 put(&c,G1_REG_DEC_CTRL5,G1_REG_DEC_CTRL5_REFPIC_MK_LEN(i->marking_bits)|G1_REG_DEC_CTRL5_IDR_PIC_E|
 G1_REG_DEC_CTRL5_IDR_PIC_ID(i->idr_id)|(i->deblock_present?G1_REG_DEC_CTRL5_FILT_CTRL_PRES:0)|
 (i->transform8x8?G1_REG_DEC_CTRL5_8X8TRANS_FLAG_E:0));
 put(&c,G1_REG_DEC_CTRL6,G1_REG_DEC_CTRL6_PPS_ID(i->pps_id)|G1_REG_DEC_CTRL6_REFIDX0_ACTIVE(1u)|G1_REG_DEC_CTRL6_REFIDX1_ACTIVE(1u));
 put(&c,G1_REG_ERR_CONC,0);
 put(&c,G1_REG_PRED_FLT,G1_REG_PRED_FLT_PRED_BC_TAP_0_0(1u)|G1_REG_PRED_FLT_PRED_BC_TAP_0_1(1019u)|G1_REG_PRED_FLT_PRED_BC_TAP_0_2(20u));
 put(&c,G1_REG_REF_BUF_CTRL,0);
 put(&c,G1_REG_REF_BUF_CTRL2,G1_REG_REF_BUF_CTRL2_APF_THRESHOLD(8u));
 put(&c,G1_REG_VALID_REF,0);put(&c,G1_REG_LT_REF,0);
 for(unsigned j=0;j<8;j++)put(&c,G1_REG_REF_PIC(j),0);
 for(unsigned j=0;j<5;j++)put(&c,G1_REG_BD_REF_PIC(j),0);
 put(&c,G1_REG_BD_P_REF_PIC,0);
 for(unsigned j=0;j<2;j++)put(&c,G1_REG_FWD_PIC(j),0);
 for(unsigned j=0;j<16;j++)put(&c,G1_REG_ADDR_REF(j),d.base);
 put(&c,G1_REG_ADDR_STR,s.base);put(&c,G1_REG_ADDR_DST,d.base);
 put(&c,G1_REG_ADDR_DIR_MV,d.base+G1_PIXELS);put(&c,G1_REG_ADDR_QTABLE,a.base);
 /* Linux reference bus format, not a Nintendo-qualified value.
  * Deliberately omit DEC_E and all interrupt/reset/ownership actions. */
 put(&c,G1_REG_CONFIG,G1_REG_CONFIG_DEC_AXI_RD_ID(0xffu)|G1_REG_CONFIG_DEC_TIMEOUT_E|
 G1_REG_CONFIG_DEC_OUT_ENDIAN|G1_REG_CONFIG_DEC_STRENDIAN_E|G1_REG_CONFIG_DEC_MAX_BURST(16u)|
 G1_REG_CONFIG_DEC_OUTSWAP32_E|G1_REG_CONFIG_DEC_INSWAP32_E|G1_REG_CONFIG_DEC_STRSWAP32_E|
 G1_REG_CONFIG_DEC_CLK_GATE_E);
 if(observed){
  /* Read-only observations from two successful standard-service runs.
   * Keep the Linux generator unchanged as the independent reference. */
  c.reg[G1_REG_CONFIG/4]&=~(G1_REG_CONFIG_DEC_AXI_RD_ID(0xffu)|G1_REG_CONFIG_DEC_CLK_GATE_E);
  c.reg[G1_REG_DEC_CTRL0/4]&=~G1_REG_DEC_CTRL0_DEC_AXI_WR_ID(0xffu);
  for(unsigned j=1;j<16;j++)put(&c,G1_REG_ADDR_REF(j),0);
  /* Both B lists and the P list are initialized as identity permutations. */
  for(unsigned group=0;group<5;group++){
   uint32_t v=0;
   for(unsigned j=0;j<3;j++){uint32_t x=3u*group+j;v|=(x<<(10u*j))|(x<<(10u*j+5u));}
   put(&c,G1_REG_BD_REF_PIC(group),v);
  }
  put(&c,G1_REG_BD_P_REF_PIC,15u|(15u<<5)|(1u<<15)|(2u<<20)|(3u<<25));
  for(unsigned group=0;group<2;group++){
   uint32_t v=0;for(unsigned j=0;j<6;j++)v|=(4u+group*6u+j)<<(5u*j);
   put(&c,G1_REG_FWD_PIC(group),v);
  }
 }
 *out=c;return G1_OK;
}

g1_result g1_generate_config(const g1_idr *i,size_t n,g1_dma_region s,
 g1_dma_region d,g1_dma_region a,g1_config *out){return generate(i,n,s,d,a,out,0);}
g1_result g1_generate_observed_config(const g1_idr *i,size_t n,g1_dma_region s,
 g1_dma_region d,g1_dma_region a,g1_config *out){return generate(i,n,s,d,a,out,1);}
