#ifndef ANI_G1_LIVE_PROTOCOL_H
#define ANI_G1_LIVE_PROTOCOL_H
#include <stdint.h>
/* Versioned decoded-picture API, not a register or physical-address API.
 * Every input/output buffer is a normal IPC buffer borrowed for one call.
 * The service must not retain an IPC buffer after returning. Only fully
 * completed, cache-coherent images may be returned by POP. */
enum {
 G1L_VERSION=1, G1L_MAGIC=0x47314c31,
 G1L_OPEN=1,G1L_SUBMIT=2,G1L_POP=3,G1L_DRAIN=4,G1L_CLOSE=5,
 G1L_CAP_STREAM=1,G1L_CAP_TILED=2,G1L_CAP_MV=4,G1L_CAP_COPY=8,
 G1L_REQUIRED=15,
 G1L_OK=0,G1L_EMPTY=1,G1L_ERROR=2,
 G1L_WIDTH=1920,G1L_HEIGHT=1088,G1L_PIXELS=3133440,
 G1L_METADATA=522240,G1L_FRAME_BYTES=3655680,G1L_INPUT_MAX=524288
};
typedef struct {uint32_t serial,width,height,layout,damage,pixels,metadata;} g1l_picture;
static inline int g1l_picture_valid(const g1l_picture*p){
 return p&&p->width==G1L_WIDTH&&p->height==G1L_HEIGHT&&p->layout==1&&!p->damage&&p->pixels==G1L_PIXELS&&p->metadata==G1L_METADATA;
}
#endif
