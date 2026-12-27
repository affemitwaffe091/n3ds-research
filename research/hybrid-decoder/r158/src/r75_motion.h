#ifndef R75_MOTION_H
#define R75_MOTION_H
#include <stdint.h>
typedef struct {int16_t dx[2],dy[2];uint8_t a,b,w,pad;} r75_key;
typedef struct {r75_key k;uint16_t x,y,w,h;} r75_rect;
#define R75_MAXRECT 32768
extern r75_rect *r75_rects;
extern int r78_mode; /* 0 baseline, 1 compare both, 2 compact only */
extern unsigned r78_nrect,r78_native,r78_complex,r78_keys;
void r78_begin(void);
extern int r75_mode;
extern r75_key *r75_grid;
extern unsigned r75_refs_for[180][180],r75_intra,r75_clamp;
#endif
