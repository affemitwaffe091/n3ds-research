#ifndef ANI_R131_PACKET_H
#define ANI_R131_PACKET_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "avcc.h"

/* Do not read padding until the complete range has been checked against
 * the referenced allocation. A packet may point into a larger buffer. */
static inline int r131_padded_range(const uint8_t *base,size_t extent,
                                    const uint8_t *data,size_t len,size_t pad)
{
    if(!base||!data||!len)return 0;
    uintptr_t b=(uintptr_t)base,d=(uintptr_t)data;
    if(d<b||d-b>extent)return 0;
    size_t off=(size_t)(d-b);
    if(len>extent-off||pad>extent-off-len)return 0;
    for(size_t i=0;i<pad;i++)if(data[len+i])return 0;
    return 1;
}
/* Three-byte Annex B start codes, same byte representation as put_nal.
 * Reject malformed input and size overflow before allocating anything. */
static inline int r131_annex_size(const uint8_t *data,size_t len,unsigned width,
                                  size_t prefix,size_t limit,size_t *result)
{
    if(!data||!len||prefix>limit)return 0;
    if(!width){
        if(len>limit-prefix)return 0;
        *result=prefix+len;return 1;
    }
    size_t off=0,k,n=prefix;const uint8_t *nal;int rc;
    while((rc=avcc_next_nal(data,len,&off,width,&nal,&k))==1){
        if(k>limit-n||3>limit-n-k)return 0;
        n+=k+3;
    }
    if(rc<0||off!=len||n==prefix)return 0;
    *result=n;return 1;
}
#endif
