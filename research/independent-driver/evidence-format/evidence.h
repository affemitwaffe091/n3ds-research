#ifndef V048_EVIDENCE_H
#define V048_EVIDENCE_H
#include <stdint.h>
#include <stddef.h>
/* An already-mounted, dedicated run directory is provided by the caller.
 * Only one file is open at a time. Never reuse stage IDs.
 * The safe callback is a platform contract, NOT a DMA fence. */
typedef struct {
 void *ctx;
 int (*storage_safe)(void *);
 int (*create)(void *,uint32_t);
 int (*write)(void *,const void *,size_t);
 int (*sync)(void *);
 int (*close)(void *);
} evidence_sink;
enum { EV_OK=0, EV_ARGUMENT=-1, EV_UNSAFE=-2, EV_CREATE=-3,
 EV_WRITE=-4, EV_SYNC=-5, EV_CLOSE=-6 };
int evidence_export(const evidence_sink *,uint32_t,const char *,size_t,const void *,size_t);
#endif
