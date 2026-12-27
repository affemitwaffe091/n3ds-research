#include "evidence.h"
static void le32(uint8_t *p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(x>>(8*i));}
static uint32_t crc(uint32_t c,const void *v,size_t n){
 const uint8_t*p=v;
 while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}
 return c;
}
int evidence_export(const evidence_sink*s,uint32_t stage,const char*m,size_t nm,const void*b,size_t nb){
 if(!s||!s->storage_safe||!s->create||!s->write||!s->sync||!s->close||!stage||stage>999999||
 !m||!nm||nm>65536||nb>8u*1024u*1024u||(!b&&nb))return EV_ARGUMENT;
 if(!s->storage_safe(s->ctx))return EV_UNSAFE;
 uint8_t h[20]={'M','V','4','8'},tail[8]={'D','O','N','E'};
 le32(h+4,1);le32(h+8,stage);le32(h+12,(uint32_t)nm);le32(h+16,(uint32_t)nb);
 uint32_t c=crc(0xffffffffu,h,sizeof h);c=crc(c,m,nm);c=crc(c,b,nb);le32(tail+4,~c);
 if(!s->create(s->ctx,stage))return EV_CREATE;
 int rc=EV_OK;
 if(!s->write(s->ctx,h,sizeof h)||!s->write(s->ctx,m,nm)||(nb&&!s->write(s->ctx,b,nb))||!s->write(s->ctx,tail,sizeof tail))rc=EV_WRITE;
 if(!rc&&!s->sync(s->ctx))rc=EV_SYNC;
 if(!s->close(s->ctx)&&!rc)rc=EV_CLOSE;
 return rc;
}
