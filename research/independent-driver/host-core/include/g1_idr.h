
#ifndef G1_IDR_H
#define G1_IDR_H
#include <stddef.h>
#include <stdint.h>
typedef enum { G1_OK=0, G1_INVALID=-1, G1_UNSUPPORTED=-2, G1_OWNERSHIP=-3,
 G1_MEMORY=-4, G1_SYNC=-5, G1_START=-6, G1_TIMEOUT=-7, G1_HW=-8,
 G1_RECOVERY=-9, G1_STATE=-10, G1_STALE=-11 } g1_result;
typedef struct {
 uint32_t width,height,profile,level,sps_id,pps_id,frame_num_bits,refs;
 uint32_t cabac,transform8x8,frame_num,idr_id,disable_deblock;
 uint32_t long_term_reference,no_output_prior;
 uint32_t direct8x8,deblock_present,nal_ref_idc,marking_bits;
 int32_t pps_initial_qp,slice_qp,qp_delta,chroma_qp_offset,second_chroma_qp_offset,alpha,beta;
 size_t slice_offset,slice_length,header_rbsp_bits;
} g1_idr;
/* Deliberately limited to one progressive 64x64 8-bit 4:2:0 High Profile
 * IDR with POC type 2 and default scaling matrices. Not a general parser. */
g1_result g1_parse_idr(const uint8_t *input,size_t length,g1_idr *out);
#endif
