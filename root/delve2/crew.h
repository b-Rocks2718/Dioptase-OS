#ifndef CREW_H
#define CREW_H
#include "frame.h"

/* The worker processes that draw the pictures. */
#define CREW_MAX 3

/* Reserve the shared memory and map the screen. 0, or -1. */
int crew_init(void);
/* Fork them. Call after all shared memory is set up and the first region is there. Without
 * spare cores the main process draws everything itself. */
void crew_start(void);
/* Tell them to leave and collect them. */
void crew_stop(void);

/* The frame to fill in for the next picture. */
struct Frame* crew_frame(void);
/* Hand it over: draw it and show it with the next refresh. Waits until the picture before it
 * is on the screen; the main process draws a band of it, too. */
void crew_draw(void);
/* Wait until no picture is in progress. */
void crew_wait(void);
/* The region has changed: everybody takes over the new one. After crew_wait. */
void crew_region(char* path, int dark);
/* Pictures shown so far, and jiffies spent drawing them. */
int crew_shown(void);
int crew_busy(void);
/* The last picture as it stands in memory, VIEW_W x VIEW_H: after crew_wait. */
unsigned short* crew_picture(void);
/* Rows of each process in the last picture. */
int crew_rows(int who);

#endif
