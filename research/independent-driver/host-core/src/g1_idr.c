
#include "g1_idr.h"
#include <string.h>
#define MAX_INPUT 131072u
typedef struct {const uint8_t *p;size_t n,i;unsigned bit,zeros;uint8_t current;int bad;size_t bits;} br;
static uint32_t get(br *b,unsigned n){
 uint32_t x=0;
 if(n>32){b->bad=1;return 0;}
 while(n--){
  if(!b->bit){
   if(b->i>=b->n){b->bad=1;return 0;}
   uint8_t c=b->p[b->i++];
   if(b->zeros==2&&c==3){
    if(b->i>=b->n||b->p[b->i]>3){b->bad=1;return 0;}
    c=b->p[b->i++];b->zeros=0;
   }
   b->zeros=c==0?(b->zeros<2?b->zeros+1:2):0;b->current=c;b->bit=8;
  }
  x=(x<<1)|((b->current>>(--b->bit))&1u);b->bits++;
 }
 return x;
}
static uint32_t ue(br *b){
 unsigned z=0;
 while(!get(b,1)){if(b->bad||++z>30){b->bad=1;return 0;}}
 return ((1u<<z)-1u)+get(b,z);
}
static int32_t se(br *b){uint32_t x=ue(b);return (x&1)?(int32_t)((x+1u)/2):-(int32_t)(x/2);}
static size_t start(const uint8_t *p,size_t n,size_t from,size_t *prefix){
 for(size_t i=from;i+2<n;i++){
  if(p[i]==0&&p[i+1]==0&&p[i+2]==1){*prefix=3;return i;}
  if(i+3<n&&p[i]==0&&p[i+1]==0&&p[i+2]==0&&p[i+3]==1){*prefix=4;return i;}
 }
 return n;
}
g1_result g1_parse_idr(const uint8_t *p,size_t n,g1_idr *out){
 if(!p||!out||n<8||n>MAX_INPUT)return G1_INVALID;
 g1_idr v={0};unsigned seen=0,deblock=0;
 size_t prefix=0,pos=start(p,n,0,&prefix);
 if(pos!=0)return G1_INVALID;
 while(pos<n){
  size_t h=pos+prefix;if(h>=n)return G1_INVALID;
  size_t np=0,end=start(p,n,h+1,&np);if(end<=h+1)return G1_INVALID;
  uint8_t nh=p[h];unsigned type=nh&31u;
  if(nh&128)return G1_INVALID;
  br b={.p=p+h+1,.n=end-h-1};
  if(type==7){
   if(seen)return G1_UNSUPPORTED;
   v.profile=get(&b,8);get(&b,8);v.level=get(&b,8);v.sps_id=ue(&b);
   if(v.profile!=100||v.sps_id>31)return G1_UNSUPPORTED;
   if(ue(&b)!=1||ue(&b)!=0||ue(&b)!=0||get(&b,1)||get(&b,1))return G1_UNSUPPORTED;
   uint32_t bits=ue(&b);if(bits>12)return G1_UNSUPPORTED;v.frame_num_bits=bits+4;
   if(ue(&b)!=2)return G1_UNSUPPORTED;
   v.refs=ue(&b);if(v.refs!=1||get(&b,1))return G1_UNSUPPORTED;
   uint32_t wm=ue(&b),hm=ue(&b);if(wm!=3||hm!=3)return G1_UNSUPPORTED;
   v.width=(wm+1)*16;v.height=(hm+1)*16;
   if(!get(&b,1))return G1_UNSUPPORTED;
   v.direct8x8=get(&b,1);if(get(&b,1))return G1_UNSUPPORTED;
   /* VUI is not consumed by this elementary IDR control. */
   seen=1;
  }else if(type==8){
   if(seen!=1)return G1_UNSUPPORTED;
   v.pps_id=ue(&b);if(v.pps_id>255||ue(&b)!=v.sps_id)return G1_UNSUPPORTED;
   v.cabac=get(&b,1);if(!v.cabac||get(&b,1)||ue(&b)!=0)return G1_UNSUPPORTED;
   if(ue(&b)>0||ue(&b)>0||get(&b,1)||get(&b,2))return G1_UNSUPPORTED;
   int32_t qp=se(&b);if(qp< -26||qp>25)return G1_UNSUPPORTED;
   v.pps_initial_qp=26+qp;
   se(&b);v.chroma_qp_offset=se(&b);
   deblock=v.deblock_present=get(&b,1);if(get(&b,1)||get(&b,1))return G1_UNSUPPORTED;
   /* The existing High Profile control includes the PPS extension. */
   v.transform8x8=get(&b,1);if(get(&b,1))return G1_UNSUPPORTED;
   v.second_chroma_qp_offset=se(&b);
   if(v.chroma_qp_offset< -12||v.chroma_qp_offset>12||v.second_chroma_qp_offset< -12||v.second_chroma_qp_offset>12)return G1_UNSUPPORTED;
   seen=2;
  }else if(type==5){
   if(seen!=2||!(nh&0x60))return G1_UNSUPPORTED;
   uint32_t first=ue(&b),slice=ue(&b),pps=ue(&b);
   if(first||!(slice==2||slice==7)||pps!=v.pps_id)return G1_UNSUPPORTED;
   v.frame_num=get(&b,v.frame_num_bits);v.idr_id=ue(&b);
   if(v.frame_num!=0||v.idr_id>65535)return G1_UNSUPPORTED;
   v.nal_ref_idc=(nh>>5)&3u;
   size_t marking_start=b.bits;
   v.no_output_prior=get(&b,1);v.long_term_reference=get(&b,1);
   v.marking_bits=(uint32_t)(b.bits-marking_start);
   if(v.long_term_reference)return G1_UNSUPPORTED;
   int32_t delta=se(&b);if(delta< -51||delta>51||v.pps_initial_qp+delta<0||v.pps_initial_qp+delta>51)return G1_UNSUPPORTED;v.qp_delta=delta;v.slice_qp=v.pps_initial_qp+delta;
   if(deblock){
    v.disable_deblock=ue(&b);if(v.disable_deblock>2)return G1_UNSUPPORTED;
    if(v.disable_deblock!=1){v.alpha=se(&b);v.beta=se(&b);if(v.alpha< -6||v.alpha>6||v.beta< -6||v.beta>6)return G1_UNSUPPORTED;}
   }
   v.header_rbsp_bits=b.bits;v.slice_offset=h;v.slice_length=end-h;
   if(v.slice_length<8)return G1_INVALID;
   seen=3;
  }else if(type!=6&&type!=9)return G1_UNSUPPORTED;
  if(b.bad)return G1_INVALID;
  pos=end;prefix=np;
 }
 if(seen!=3)return G1_INVALID;
 *out=v;return G1_OK;
}
