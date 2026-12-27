#ifndef G1_CANDIDATE_H
#define G1_CANDIDATE_H
#include "base_config.h"
/* Returns register data only; never probes or submits hardware. */
int dependent_config(uint32_t bus,size_t stream_bytes,g1_config *out);
#endif
