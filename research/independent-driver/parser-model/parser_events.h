#pragma once
#include <stddef.h>
#include <stdint.h>
/* Mock hardware parser events. The callback data is valid only during the call.
   This layer does not submit hardware jobs or claim physical decoder ownership. */
typedef struct {
 unsigned packet_id;
 const uint32_t *config;
 size_t config_words;
 const unsigned char *auxiliary;
 size_t auxiliary_bytes;
} ParserJob;
typedef int (*ParserJobFn)(void *context,const ParserJob *job);
typedef int (*ParserPictureFn)(void *context,unsigned packet_id,unsigned width,unsigned height);
typedef struct {ParserJobFn job;ParserPictureFn picture;void *context;} ParserEvents;
typedef struct {unsigned dispatches,outputs,errors,allocations,frees,peak_live;} ParserStats;
int parser_begin(size_t packet_capacity,const ParserEvents *events);
int parser_feed(const unsigned char *packet,size_t bytes,unsigned packet_id);
int parser_end(ParserStats *stats);
