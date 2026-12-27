
#ifndef G1_WIRE_ADAPTER_H
#define G1_WIRE_ADAPTER_H
#include "g1_service.h"
#include <stdint.h>
enum { W_HELLO=1,W_PUSH=2,W_SUBMIT=3,W_FETCH=4,W_RESET=5,W_POLL=6,
 W_BLOCK=192,W_FRAME=2450,W_VERSION=2,W_CAP_WORDS=64 };
#define W_MSG(id,n) (((uint32_t)(id)<<16)|((uint32_t)(n)<<6))
typedef struct {
 g1_service *core;
 uint64_t session,job;
 unsigned used,ready;
 uint8_t input[W_FRAME],output[G1_PIXELS];
} g1_wire;
g1s_result wire_connect(g1_wire *w,g1_service *s);
g1s_result wire_disconnect(g1_wire *w);
void wire_dispatch(g1_wire *w,uint32_t p[W_CAP_WORDS]);
#endif
