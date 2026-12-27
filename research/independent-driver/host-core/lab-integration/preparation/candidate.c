/* Offline configuration preparation. Slot 15 is an unqualified v046
 * candidate; never write this configuration to hardware from this layer. */
#include "candidate.h"
#define BIT(n) (UINT32_C(1) << (n))
#include "../../reference/hantro_g1_regs.h"
#include <string.h>
static void put(g1_config *config,unsigned reg,uint32_t v){
 config->reg[reg/4]=v;config->valid|=UINT64_C(1)<<(reg/4);
}
int dependent_config(uint32_t bus,size_t stream_bytes,g1_config *out){
 if(!out||!lab_arena_bus_valid(bus)||stream_bytes!=7612u||
    stream_bytes>DEP_STREAM_CAP-64)return 0;
 g1_config storage={0};g1_config *config=&storage;
 for(unsigned j=2;j<50;j++)put(config,j*4,0);
 put(config,51*4,0);put(config,55*4,0);
 put(config,G1_REG_DEC_CTRL0,G1_REG_DEC_CTRL0_PIC_TOPFIELD_E|
     G1_REG_DEC_CTRL0_WRITE_MVS_E|G1_REG_DEC_CTRL0_PICORD_COUNT_E|G1_REG_DEC_CTRL0_MVC_E);
 put(config,G1_REG_DEC_CTRL1,G1_REG_DEC_CTRL1_PIC_MB_WIDTH(40)|
     G1_REG_DEC_CTRL1_PIC_MB_HEIGHT_P(30)|G1_REG_DEC_CTRL1_REF_FRAMES(6));
 put(config,G1_REG_DEC_CTRL3,G1_REG_DEC_CTRL3_START_CODE_E|
     G1_REG_DEC_CTRL3_INIT_QP(32)|G1_REG_DEC_CTRL3_STREAM_LEN(stream_bytes));
 put(config,G1_REG_DEC_CTRL4,G1_REG_DEC_CTRL4_CABAC_E|
     G1_REG_DEC_CTRL4_DIR_8X8_INFER_E|G1_REG_DEC_CTRL4_FRAMENUM_LEN(9));
 put(config,G1_REG_DEC_CTRL5,G1_REG_DEC_CTRL5_8X8TRANS_FLAG_E|
     G1_REG_DEC_CTRL5_REFPIC_MK_LEN(2)|G1_REG_DEC_CTRL5_IDR_PIC_E);
 put(config,G1_REG_DEC_CTRL6,G1_REG_DEC_CTRL6_PPS_ID(1)|G1_REG_DEC_CTRL6_REFIDX0_ACTIVE(2)|
     G1_REG_DEC_CTRL6_REFIDX1_ACTIVE(2)|G1_REG_DEC_CTRL6_POC_LENGTH(10));
 put(config,G1_REG_PRED_FLT,G1_REG_PRED_FLT_PRED_BC_TAP_0_0(1)|
     G1_REG_PRED_FLT_PRED_BC_TAP_0_1(1019)|G1_REG_PRED_FLT_PRED_BC_TAP_0_2(20));
 put(config,G1_REG_REF_BUF_CTRL2,G1_REG_REF_BUF_CTRL2_APF_THRESHOLD(8));
 put(config,G1_REG_VALID_REF,1u<<16);
 for(unsigned j=0;j<16;j++)put(config,G1_REG_ADDR_REF(j),bus+BASE_PICTURE);
 for(unsigned group=0;group<5;group++){
  uint32_t v=0;for(unsigned j=0;j<3;j++){uint32_t x=group*3+j;v|=(x<<(j*10))|(x<<(j*10+5));}
  put(config,G1_REG_BD_REF_PIC(group),v);
 }
 put(config,G1_REG_BD_P_REF_PIC,15u|(15u<<5)|(15u<<10)|(1u<<15)|(2u<<20)|(3u<<25));
 for(unsigned group=0;group<2;group++){
  uint32_t v=0;for(unsigned j=0;j<6;j++)v|=(4u+group*6u+j)<<(5*j);
  put(config,G1_REG_FWD_PIC(group),v);
 }
 put(config,G1_REG_ADDR_STR,bus+DEP_STREAM);put(config,G1_REG_ADDR_DST,bus+DEP_PICTURE);
 put(config,G1_REG_ADDR_DIR_MV,bus+DEP_PICTURE+PIXELS);put(config,G1_REG_ADDR_QTABLE,bus+DEP_AUX);
 put(config,G1_REG_CONFIG,G1_REG_CONFIG_DEC_TIMEOUT_E|G1_REG_CONFIG_DEC_OUT_ENDIAN|
     G1_REG_CONFIG_DEC_STRENDIAN_E|G1_REG_CONFIG_DEC_MAX_BURST(16)|
     G1_REG_CONFIG_DEC_OUTSWAP32_E|G1_REG_CONFIG_DEC_INSWAP32_E|G1_REG_CONFIG_DEC_STRSWAP32_E);
 if(config->valid!=(((UINT64_C(1)<<50)-4)|(UINT64_C(1)<<51)|(UINT64_C(1)<<55)))return 0;
 *out=storage;
 return 1;
}
