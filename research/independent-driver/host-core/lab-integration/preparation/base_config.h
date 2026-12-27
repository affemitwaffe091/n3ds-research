#ifndef V049_BASE_CONFIG_H
#define V049_BASE_CONFIG_H
#include "g1_config.h"
#include "layout.h"
/* Fixed ordinary AVC anchor, never an MVC submission. */
int base_config(uint32_t arena_address,size_t stream_bytes,g1_config *out);
#endif
