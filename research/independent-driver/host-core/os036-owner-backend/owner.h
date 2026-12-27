
#ifndef G1_OWNER_BACKEND_H
#define G1_OWNER_BACKEND_H
#include "g1_driver.h"
/* The owner interface must be supplied by a legitimate platform hardware
 * owner. No address mapping, permission changes or reset guessing here.
 * fence() must prove device writes have drained and return to idle;
 * failure retains ownership and allocations. All callbacks bounded. */
typedef struct {
 int (*claim)(void *);
 int (*release)(void *);
 int (*initialize)(void *);
 int (*read_word)(void *,unsigned,uint32_t *);
 int (*write_word)(void *,unsigned,uint32_t);
 int (*barrier)(void *);
 int (*fence)(void *,int possibly_started);
 uint64_t (*now_us)(void *);
 void (*wait_step)(void *);
} g1_owner_port;
typedef struct {
 const g1_owner_port *port;
 void *port_ctx;
 const g1_prepare_ops *memory;
 void *memory_ctx;
 unsigned held,started;
 uint32_t sequence;
} g1_owner;
int g1_owner_setup(g1_owner *,const g1_owner_port *,void *,const g1_prepare_ops *,void *);
extern const g1_backend g1_owner_backend;
#endif
