#ifndef G1_SERVICE_H
#define G1_SERVICE_H
#include "g1_driver.h"
/* Portable service core. Place this object and backend context in the SERVER,
 * never in client memory. Initialize once before publication; do not reinitialize
 * a live service. All public operations serialize via supplied lock.
 * Only one dedicated worker may invoke worker_step. Backend remains responsible
 * for legitimate hardware reservation, completion and DMA quiescence. */
enum { G1S_INPUT_CAP=131072, G1S_TIMEOUT_MAX=1000000 };
typedef enum { G1S_IDLE,G1S_QUEUED,G1S_RUNNING,G1S_COMPLETE,G1S_QUARANTINE,
 G1S_RECOVERING } g1s_state;
typedef enum { G1S_OK=0,G1S_INVALID=-1,G1S_BUSY=-2,G1S_SESSION=-3,
 G1S_JOB=-4,G1S_NOT_READY=-5,G1S_STOPPING=-6 } g1s_result;
typedef struct {void (*lock)(void *);void (*unlock)(void *);void *ctx;} g1s_lock;
typedef struct {g1s_state state;g1_result result;size_t bytes;} g1s_report;
typedef struct {
 g1s_lock guard;
 const g1_backend *backend;
 void *backend_ctx;
 g1_driver driver;
 g1s_state state;
 uint64_t session,job,next_session,next_job,timeout_us;
 size_t input_bytes;
 g1_result result;
 int stopping;
 uint8_t input[G1S_INPUT_CAP],output[G1_PIXELS];
} g1_service;
g1s_result g1s_init(g1_service *s,g1s_lock guard,const g1_backend *backend,void *backend_ctx);
g1s_result g1s_connect(g1_service *s,uint64_t *session);
g1s_result g1s_disconnect(g1_service *s,uint64_t session);
g1s_result g1s_submit(g1_service *s,uint64_t session,const void *input,size_t bytes,uint64_t timeout,uint64_t *job);
g1s_result g1s_query(g1_service *s,uint64_t session,uint64_t job,g1s_report *out);
g1s_result g1s_collect(g1_service *s,uint64_t session,uint64_t job,void *output,size_t capacity,g1s_report *report);
/* Worker calls run outside lock for backend IO. Request handlers never
 * access driver, backend_ctx, or in-flight buffers while a worker is active. */
g1s_result g1s_worker_step(g1_service *s);
/* Supervisor/worker only. No untrusted request can initiate recovery. */
g1s_result g1s_worker_recover(g1_service *s);
void g1s_request_stop(g1_service *s);
int g1s_can_stop(g1_service *s);
#endif
