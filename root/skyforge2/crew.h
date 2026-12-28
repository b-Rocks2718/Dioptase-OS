#ifndef CREW_H
#define CREW_H
/* User-mode drawing on one to four cores. Initialize after fx_init and land_init,
 * start after touching all shared allocations, stop before closing the screen. */
#include "frame.h"

int crew_init(void);
void crew_start(void);
/* For a packed map opened before fork. Call once immediately after start. */
void crew_unpack(void);
void crew_stop(void);
/* Fill the free frame, then submit it. On the machine the previous order
 * is finished before submission returns. The new order may still be drawing.
 * Mark map edits during the next beat. Only the parent consumes those marks.
 * Drain before replacing shared resources. A cut drains automatically. */
struct Frame* crew_frame(void);
void crew_draw(void);
void crew_wait(void);
unsigned short* crew_picture(void);
int crew_shown(void);
/* 1 once land and sky are complete round the eye of the last frame, after a cut behind a page with Frame.covered. */
int crew_settled(void);
int crew_busy(void);
/* Cumulative wall time in jiffies through each barrier, excluding refresh waits. The land has a barrier only after a cut. */
#define LAND_STAGE 0
#define RAY_STAGE 1
#define BAND_STAGE 2                 /* from the ring to the picture, and what is drawn over it */
#define COPY_STAGE 3
#define STAGES 4
int crew_time(int stage);
#endif
