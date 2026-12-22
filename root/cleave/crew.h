#ifndef CLEAVE_CREW_H
#define CLEAVE_CREW_H
#include "render.h"

/* The worker processes: they draw the picture and paint the walls. */

#define CREW_MAX 3

/* Reserve the shared memory and map the screen. Returns 0 or -1. */
int crew_init(void);

/* Fork the workers. Call after all shared memory is set up. With no spare
 * cores the main process does each order itself, before it goes on. */
void crew_start(void);

/* Tell the workers to leave and collect them. */
void crew_stop(void);

/* The display list to fill for the next picture. */
struct Frame* crew_frame(void);

/* Hand over the filled display list: draw it and show it on the next refresh.
 * Waits until the picture before it is on the screen. */
void crew_draw(void);

/* Unpack the pictures: once, with the numbers of jobs that surf_init,
 * models_init and tool_init returned. Returns when done. */
void crew_prepare(int walls, int things, int tool);

/* Paint all walls, as surf_begin has listed them. Returns when done. */
void crew_paint(int before, int jobs);

/* Wait until nothing is in progress; a picture is helped along. */
void crew_wait(void);

/* Pictures shown so far. */
int crew_shown(void);

/* Jiffies spent drawing pictures so far, from order to last row. */
int crew_busy(void);

/* Wait until the last picture has been shown, then turn the screen black. */
void crew_blank(void);

#endif
