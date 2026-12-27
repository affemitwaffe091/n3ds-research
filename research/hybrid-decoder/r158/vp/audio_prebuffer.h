#ifndef ANI3DS_AUDIO_PREBUFFER_H
#define ANI3DS_AUDIO_PREBUFFER_H
#include <stdint.h>
#include <math.h>

/* The decoder needs room for a packet before starting another audio step. */
#define AUDIO_PACKET_ROOM 3

static inline int audio_prebuffer_ready(int free_slots, double buffered_seconds)
{
    return free_slots < AUDIO_PACKET_ROOM || buffered_seconds > 0.4;
}

/* Once the DSP queue drains mid-playback, pause until the same prebuffer
 * threshold used at startup. Otherwise each newly queued short PCM
 * buffer plays immediately and repeated underruns become audible. */
static inline int audio_rebuffer_step(int holding, int started, int audio_done,
                                      int pending, int free_slots, double ahead)
{
    if (!started || audio_done) return 0;
    if (!pending) return 1;
    if (!holding) return 0;
    return !audio_prebuffer_ready(free_slots, ahead);
}

/* After a network underrun, PCM alone may last less than one second.
 * Let the compressed packet queue refill too, without increasing its
 * existing memory budget. EOF, memory pressure and a bounded wait
 * always release this optional extra hold once PCM is ready. */
static inline int audio_read_ahead_hold(int network,int eof,int budget_full,
                                        uint64_t elapsed,double audio_seconds,
                                        double video_seconds,int has_video)
{
    if(!network||eof||budget_full||elapsed>=8000)return 0;
    if(!isfinite(audio_seconds)||audio_seconds<3.0)return 1;
    return has_video&&(!isfinite(video_seconds)||video_seconds<3.0);
}
/* Only fail early when local queues themselves prevent the reader
 * from ever reaching missing audio. Slow network alone is not a stall.
 * The caller resets this clock on APT restore and explicit seeks. */
static inline int video1080_read_ahead_hold(int network,int eof,int budget_full,
                                             uint64_t elapsed,double audio_seconds,
                                             double video_seconds,int has_audio)
{
    if(!network||eof||budget_full||elapsed>=15000)return 0;
    if(has_audio&&(!isfinite(audio_seconds)||audio_seconds<5.0))return 1;
    return !isfinite(video_seconds)||video_seconds<5.0;
}
/* Local SD may stall for many seconds on competing writes. Bound the
 * optional fill wait; use existing byte limits and never wait at EOF. */
static inline int r131e_local_hold(int eof,int budget_full,uint64_t elapsed,
                                  double audio_seconds,double video_seconds,
                                  int has_audio,int has_video,int refill)
{
    if(eof||budget_full||elapsed>=(refill?12000u:20000u))return 0;
    const double target=refill?5.0:8.0;
    return (has_audio&&(!isfinite(audio_seconds)||audio_seconds<target))||
           (has_video&&(!isfinite(video_seconds)||video_seconds<target));
}
typedef struct { uint64_t since; int active; } startup_audio_stall;
static inline int startup_audio_stalled(startup_audio_stall *s,uint64_t now,
                                        int enabled,int reader_blocked,int audio_empty)
{
    if (!enabled || !reader_blocked || !audio_empty) { s->active=0; return 0; }
    if (!s->active || now<s->since) { s->active=1;s->since=now;return 0; }
    return now-s->since>=10000;
}
#endif
