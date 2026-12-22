#ifndef CLEAVE_TOOL_H
#define CLEAVE_TOOL_H
#include "render.h"

/* The device that opens clefts, as its bearer sees it: pictures rendered in
 * advance by tools/gen_tool.py, each kept in several shades of light. */

#define TOOL_W 160
#define TOOL_H 136
#define TOOL_RUNS 5                  /* covered stretches in a row, at most */
#define TOOL_SHADES 5

/* The pictures: at rest with a teal or an amber stone, firing either, and
 * holding a box. */
#define TOOL_REST 0
#define TOOL_FIRE 2
#define TOOL_HOLD 4
#define TOOL_PICTURES 5

/* Reserve memory and read the file. Returns the number of jobs tool_prepare
 * has to do before anything is drawn, or -1. */
int tool_init(void);
void tool_prepare(int job);

/* For the raster: a picture (its number * TOOL_SHADES + shade), and for each
 * of its rows TOOL_RUNS pairs of first and end column. The widest is the first;
 * equal ones at the end mean nothing. */
unsigned short* tool_picture(int which);
unsigned char* tool_runs(int which);

/* Forget how it was moving, for a new chamber. */
void tool_reset(void);

/* Follow the player's motion by one tick. */
void tool_tick(void);

/* Put it into a picture; seen says whether it belongs there. */
void tool_show(struct Frame* f, int seen);

#endif
