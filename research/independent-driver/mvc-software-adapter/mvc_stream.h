#ifndef MVC_STREAM_H
#define MVC_STREAM_H
#include <stddef.h>
#include <stdint.h>
typedef struct mvc_stream mvc_stream;
/* Both views are tightly packed NV12. Pointers are valid during callback only. */
typedef int (*mvc_pair_cb)(void *,unsigned,unsigned,int64_t,const uint8_t *,const uint8_t *,size_t);
enum { MVC_SUCCESS=0, MVC_ARGUMENT=-1, MVC_MEMORY=-2, MVC_FORMAT=-3, MVC_LIMIT=-4, MVC_DECODE=-5, MVC_CALLBACK=-6, MVC_STATE=-7 };
int mvc_stream_open(mvc_stream **out,size_t max_nal,size_t max_pixels,mvc_pair_cb cb,void *ctx);
int mvc_stream_feed(mvc_stream *s,const uint8_t *p,size_t n);
int mvc_stream_finish(mvc_stream *s);
void mvc_stream_close(mvc_stream **s);
#endif
