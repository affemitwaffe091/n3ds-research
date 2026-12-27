
#ifndef G1_DRIVER_H
#define G1_DRIVER_H
#include "g1_config.h"
typedef struct {void *data;size_t size;uintptr_t token;} g1_buffer;
typedef enum {G1_IDLE,G1_BUSY,G1_DONE,G1_ERROR,G1_UNKNOWN} g1_status;
typedef enum {G1_CLOSED,G1_OWNED,G1_RUNNING,G1_QUARANTINED} g1_state;
/* Backend contract: exclusive ownership is supplied by the platform; never
 * infer it from idle or a service connection. The portable layer produces a data-only register image; only
 * the platform backend may perform authorized dispatch. A successful quiesce guarantees no outstanding DMA.
 * All callbacks must return within bounded time, including on failure.
 * allocate succeeds with an owned, unique handle or fails with a zeroed
 * descriptor. validate also checks device-side bounds and ownership; the
 * portable layer cannot verify physical aliases. initialize and quiesce
 * preserve the backend session contract until release. A quiesced session
 * must be ready for the next submission. Zero-initialize g1_driver before
 * first use. Calls are single-threaded; backend owns synchronization. */
typedef struct {
 int (*claim)(void *ctx);
 int (*initialize)(void *ctx);
 int (*allocate)(void *ctx,size_t n,g1_buffer *b);
 int (*validate)(void *ctx,const g1_buffer *b);
 int (*sync)(void *ctx,g1_buffer *b,int for_device);
 int (*address)(void *ctx,const g1_buffer *b,uint32_t *address);
 int (*submit_idr)(void *ctx,const g1_idr *idr,const g1_config *config,const g1_buffer *in,size_t bytes,g1_buffer *out,const g1_buffer *aux,uint32_t sequence);
 g1_status (*status)(void *ctx,uint32_t *sequence);
 uint64_t (*now_us)(void *ctx);
 void (*wait_step)(void *ctx);
 int (*quiesce)(void *ctx);
 void (*free_buffer)(void *ctx,g1_buffer *b);
 int (*release)(void *ctx);
} g1_backend;
typedef enum {G1_PROFILE_NINTENDO=0,G1_PROFILE_LINUX=1} g1_profile;
typedef struct {
 const g1_backend *ops;void *ctx;g1_state state;
 g1_buffer in,out,aux;uint32_t sequence;
 int claimed;g1_profile profile;
} g1_driver;
/* Preparation-only lifecycle: never has a hardware owner or submit callback.
 * Zero-initialize the preparation object. Caller must not publish these buffers to a device. */
typedef struct {
 int (*allocate)(void *,size_t,g1_buffer *);
 int (*validate)(void *,const g1_buffer *);
 int (*sync)(void *,g1_buffer *,int);
 int (*address)(void *,const g1_buffer *,uint32_t *);
 void (*free_buffer)(void *,g1_buffer *);
} g1_prepare_ops;
typedef struct {
 g1_buffer in,out,aux;
 g1_idr idr;
 size_t stream_bytes;
 g1_config config;
} g1_prepared;
g1_result g1_prepare_profile(g1_prepared *p,const g1_prepare_ops *ops,void *ctx,
 const uint8_t *input,size_t length,g1_profile profile);
g1_result g1_prepare_only(g1_prepared *p,const g1_prepare_ops *ops,void *ctx,
 const uint8_t *input,size_t length);
void g1_discard_prepared(g1_prepared *p,const g1_prepare_ops *ops,void *ctx);
g1_result g1_open_profile(g1_driver *d,const g1_backend *ops,void *ctx,g1_profile profile);
g1_result g1_open(g1_driver *d,const g1_backend *ops,void *ctx);
g1_result g1_decode_idr(g1_driver *d,const uint8_t *data,size_t length,uint8_t *output,size_t capacity,uint64_t timeout_us);
g1_result g1_close(g1_driver *d);
#endif
