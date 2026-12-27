#ifndef ANI3DS_PLAYBACK_SYNC_H
#define ANI3DS_PLAYBACK_SYNC_H

#include <math.h>

/* Standard top screen only. Keep at least one source pixel per displayed
 * pixel, 16px MVD alignment and full resolution for normal cadence. */
static inline int playback_compact_480(double interval,int screen,int w,int h,
                                       int visible_w,int visible_h)
{
    return interval >= 1.0/61 && interval <= 1.0/50 && screen==400 &&
           h==480 && w>=800 && w<=1024 &&
           w/2>=visible_w && h/2>=visible_h;
}

/* A clean demux EOF can also mean a server cut a short file off.
 * Allow timestamp rounding and retain the existing long-film tolerance. */
static inline int playback_early_eof(double pos, double duration)
{
    return duration > 0 && isfinite(duration) &&
           pos < duration - fmin(20.0, fmax(0.25, duration * 0.05));
}

/* Hold the audio clock while the video decoder catches up. A future frame
 * already waiting in the ring means the current picture is due to stay up. */
static inline int playback_hold_audio(int holding, double clock, double shown,
                                      double next, int video_ended, double frame_interval)
{
    if (video_ended || !isfinite(shown) || next > clock + 0.02) return 0;
    double threshold = holding ? 0.10 : 0.35;
    return clock - shown > fmax(threshold, 2 * frame_interval);
}

/* Hybrid reconstruction can arrive in bursts. Intervene before the
 * regular 180ms display-drop threshold, without changing regular MVD. */
static inline int playback_hybrid_hold_audio(int holding,double clock,double shown,
                                             double next,int ended,double interval)
{
    if(ended||!isfinite(shown)||next>clock+0.02)return 0;
    return clock-shown>fmax(holding?0.045:0.120,(holding?1.0:3.0)*interval);
}

/* Legacy catch-up hysteresis. Fast multi-buffer mode limits the correction
 * cadence to avoid repeatedly skipping while a prior correction travels
 * through the decoder's reorder queue. */
static inline int playback_catching_up(int active,double lag)
{
    return lag>0.10?1:lag<0.03?0:active;
}
static inline int playback_fast_skip_ready(int active,double lag,
                                           unsigned submitted,unsigned next_skip)
{
    return active&&lag>0.10&&submitted>=next_skip;
}

#endif
