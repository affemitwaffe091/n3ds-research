#ifndef ANI_HYBRID88_H
#define ANI_HYBRID88_H
#include <3ds.h>
#include <citro2d.h>
/* One bounded rolling decoding session, owned by the player decoder thread.
 * Main alone owns GPU resources and consumes ready presentation IDs. */
enum { HY88_PRESENT_MAX=48, HY88_MAX=180, HY88_PACKET_MAX=384*1024, HY88_WARM_MAX=512*1024, HY88_BYTES_MAX=8*1024*1024 };
/* Optional borrowed padded buffer, owned by the input slot until release.
 * Each decoder takes an independent AVBufferRef before submission. */
struct AVBufferRef;
typedef struct { const u8 *data; unsigned size; double pts; struct AVBufferRef *buf; } hy88_packet;
extern int vp_r101_warm,vp_r101_qa_rate;
extern int vp_r100_continuous; /* compatible IDRs, no session teardown */
extern int vp_r104_expand,vp_r104_predict;
extern int vp_r108_enable;
extern unsigned vp_r108_mvd_us,vp_r108_mvd_calls;

extern int vp_r105_mode; /* 0 r104, 1 deadline, 2 deadline + calibration */
void hy105_trace(int drawing,unsigned ring,int due,int hold,double clock);
int hy88_setup(void);
unsigned hy88_capacity(void);
size_t vp_r119_heap_free(void);
void hy119_report(double media,int paused,unsigned ready);

void hy88_cleanup(void);
int hy88_run(const hy88_packet *pack,unsigned count,unsigned refs);
/* 1=AU, 0=end of GOP, 2=temporarily unavailable (nonblocking only), -1=error */
typedef int (*hy90_next)(void *opaque,unsigned seq,unsigned slot,hy88_packet *out,int wait,int warm);
typedef void (*hy93_release)(void *opaque,unsigned slot);
int hy90_run(hy90_next next,hy93_release release,void *opaque,unsigned refs);

void hy120_fault(const char *worker,const char *file,const char *func,unsigned line,unsigned id,int code,const u32 *words,unsigned spare,unsigned selected);
extern int vp_r120_stress;
extern unsigned vp_r121_requested;
int hy121_prepare(size_t free_heap,int strict);
unsigned hy121_capacity(void);
void hy121_report(const char *phase);
void hy121_cleanup(void);
void hy120_save(void);
void hy88_cancel(void);
void hy88_clear_cancel(void);
int hy88_pump(unsigned *id,double *pts); /* -1 failure, 0 wait, 1 ready */
int hy88_scene(unsigned id,float x,float y,float w,float h,C3D_RenderTarget *target);
int hy88_consume(unsigned id); /* 1 MVD, 2 prediction, 0 failure */
#endif
