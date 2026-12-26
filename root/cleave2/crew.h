#ifndef CLEAVE_CREW_H
#define CLEAVE_CREW_H
#include "render.h"

/* The worker processes: they draw the picture and paint the walls, those of the
 * regions around as well, whenever a picture is finished before its time. One
 * more process does nothing but read regions from the disk. */

#define CREW_MAX 3

/* Reserve the shared memory and map the screen. Returns 0 or -1. */
int crew_init(void);

/* Fork the processes. Call after all shared memory is set up. With no spare
 * cores the main process does each order itself, before it goes on. */
void crew_start(void);

/* Tell them to leave and collect them. */
void crew_stop(void);

/* The display list to fill for the next picture. */
struct Frame* crew_frame(void);

/* Hand over the filled display list: draw it and show it on the next refresh.
 * Waits until the picture before it is on the screen. */
void crew_draw(void);

/* Unpack the pictures: once, with the numbers of jobs that models_init and
 * tool_init returned. Returns when done. */
void crew_prepare(int things, int tool);

/* Paint the walls of a slot, as its list says (surf.h): now, and return when it
 * is done; or between pictures. Only one slot can have its turn at a time:
 * crew_painting tells which, or -1 when all is painted. */
void crew_paint(int slot);
void crew_paint_later(int slot);
int crew_painting(void);

/* Have a region read into an empty slot, together with its painted sky, and made
 * ready to be painted. crew_loading is 1 until that has happened; then 0, or -1
 * if it did not work. */
void crew_load(int slot, int region, char* path);
int crew_loading(void);

/* Wait until no picture is in progress; it is helped along. */
void crew_wait(void);

/* Pictures shown so far. */
int crew_shown(void);

/* Jiffies spent drawing pictures so far, from order to last row. */
int crew_busy(void);

/* Wait until the last picture has been shown, then turn the screen black. */
void crew_blank(void);

#endif
