/* SPDX-License-Identifier: GPL-2.0
 * Ordinary AVC parameter layout derived from the retained public Linux
 * Hantro G1 implementation and the physically qualified v048d bus format.
 * This translation unit builds data only, not hardware operations. */
#include "base_config.h"
#include <string.h>
#define BIT(n) (UINT32_C(1)<<(n))
#include "../../reference/hantro_g1_regs.h"
static void put(g1_config*c,unsigned reg,uint32_t v){
 c->reg[reg/4]=v;c->valid|=UINT64_C(1)<<(reg/4);
}
int base_config(uint32_t arena_address,size_t stream_bytes,g1_config*out){
 if(!out||!lab_arena_bus_valid(arena_address)||stream_bytes!=14911u||
 stream_bytes+64>BASE_STREAM_CAP)return 0;
 g1_config c={0};
 for(unsigned j=2;j<50;j++)put(&c,j*4,0);
 put(&c,51*4,0);put(&c,55*4,0);
 /* Validated base-fields.json: progressive High, CABAC, six advertised
  * reference slots, empty IDR DPB, POC type zero, no crop or scaling lists. */
 put(&c,G1_REG_DEC_CTRL0,G1_REG_DEC_CTRL0_PIC_TOPFIELD_E|
     G1_REG_DEC_CTRL0_WRITE_MVS_E|G1_REG_DEC_CTRL0_PICORD_COUNT_E);
 put(&c,G1_REG_DEC_CTRL1,G1_REG_DEC_CTRL1_PIC_MB_WIDTH(40)|
     G1_REG_DEC_CTRL1_PIC_MB_HEIGHT_P(30)|G1_REG_DEC_CTRL1_REF_FRAMES(6));
 put(&c,G1_REG_DEC_CTRL3,G1_REG_DEC_CTRL3_START_CODE_E|
     G1_REG_DEC_CTRL3_INIT_QP(32)|G1_REG_DEC_CTRL3_STREAM_LEN((uint32_t)stream_bytes));
 put(&c,G1_REG_DEC_CTRL4,G1_REG_DEC_CTRL4_CABAC_E|
     G1_REG_DEC_CTRL4_DIR_8X8_INFER_E|G1_REG_DEC_CTRL4_FRAMENUM_LEN(9));
 put(&c,G1_REG_DEC_CTRL5,G1_REG_DEC_CTRL5_8X8TRANS_FLAG_E|
     G1_REG_DEC_CTRL5_REFPIC_MK_LEN(2)|G1_REG_DEC_CTRL5_IDR_PIC_E);
 put(&c,G1_REG_DEC_CTRL6,G1_REG_DEC_CTRL6_PPS_ID(0)|
     G1_REG_DEC_CTRL6_REFIDX0_ACTIVE(2)|G1_REG_DEC_CTRL6_REFIDX1_ACTIVE(2)|
     G1_REG_DEC_CTRL6_POC_LENGTH(10));
 put(&c,G1_REG_PRED_FLT,G1_REG_PRED_FLT_PRED_BC_TAP_0_0(1)|
     G1_REG_PRED_FLT_PRED_BC_TAP_0_1(1019)|G1_REG_PRED_FLT_PRED_BC_TAP_0_2(20));
 put(&c,G1_REG_REF_BUF_CTRL2,G1_REG_REF_BUF_CTRL2_APF_THRESHOLD(8));
 /* Empty reference validity. As in public G1 AVC code, all placeholder
  * references point to owned picture storage rather than unowned memory. */
 put(&c,G1_REG_VALID_REF,0);put(&c,G1_REG_LT_REF,0);
 for(unsigned j=0;j<16;j++)put(&c,G1_REG_ADDR_REF(j),arena_address+BASE_PICTURE);
 for(unsigned group=0;group<5;group++){
  uint32_t v=0;for(unsigned j=0;j<3;j++){uint32_t x=group*3+j;v|=(x<<(j*10))|(x<<(j*10+5));}
  put(&c,G1_REG_BD_REF_PIC(group),v);
 }
 put(&c,G1_REG_BD_P_REF_PIC,15u|(15u<<5)|(1u<<15)|(2u<<20)|(3u<<25));
 for(unsigned group=0;group<2;group++){
  uint32_t v=0;for(unsigned j=0;j<6;j++)v|=(4u+group*6u+j)<<(5*j);
  put(&c,G1_REG_FWD_PIC(group),v);
 }
 put(&c,G1_REG_ADDR_STR,arena_address+BASE_STREAM);
 put(&c,G1_REG_ADDR_DST,arena_address+BASE_PICTURE);
 put(&c,G1_REG_ADDR_DIR_MV,arena_address+BASE_PICTURE+PIXELS);
 put(&c,G1_REG_ADDR_QTABLE,arena_address+BASE_AUX);
 put(&c,G1_REG_CONFIG,G1_REG_CONFIG_DEC_TIMEOUT_E|G1_REG_CONFIG_DEC_OUT_ENDIAN|
     G1_REG_CONFIG_DEC_STRENDIAN_E|G1_REG_CONFIG_DEC_MAX_BURST(16)|
     G1_REG_CONFIG_DEC_OUTSWAP32_E|G1_REG_CONFIG_DEC_INSWAP32_E|G1_REG_CONFIG_DEC_STRSWAP32_E);
 if(c.valid!=(((UINT64_C(1)<<50)-4)|(UINT64_C(1)<<51)|(UINT64_C(1)<<55)))return 0;
 if(c.reg[3]&G1_REG_DEC_CTRL0_MVC_E)return 0;
 *out=c;return 1;
}
