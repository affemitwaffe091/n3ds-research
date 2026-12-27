#ifndef G1_SHARED_PROTOCOL_H
#define G1_SHARED_PROTOCOL_H
#include <stdint.h>
enum { GS_MAGIC=0x47315332u,GS_VERSION=2,GS_MAP=30,GS_PAGE=4096,
 GS_INPUT=524288,GS_PIXELS=3133440,GS_METADATA=522240,GS_FRAME=3655680,
 GS_INIT=1,GS_FEED=2,GS_POP=3,GS_PEEK=4,GS_CLOSE=5,GS_PP_ENABLE=6,GS_PP_SELECT=7,GS_PP_DISABLE=8,GS_PP_COUNT=11,
 GS_OK=0,GS_EMPTY=1,GS_ERROR=2,GS_TERMINAL=3,
 GS_STARTING=0,GS_ACTIVE=1,GS_CLOSED=2,GS_FAILED=3 };
/* One synchronous request at a time; each cache line has one writer. No
 * caller-provided addresses. The arena mapping lives for the entire session. */
typedef struct {uint32_t seq,cmd,serial,bytes,end,pad[11];} gs_request;
typedef struct {uint32_t seq,result,serial,offset,idr,state,width,height,layout,damage,pad[6];} gs_reply;
typedef struct {gs_request req;gs_reply rep;} gs_mailbox;
_Static_assert(sizeof(gs_request)==64&&sizeof(gs_reply)==64,"mailbox lines");
#endif
