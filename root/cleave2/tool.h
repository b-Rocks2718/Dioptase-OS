#ifndef CLEAVE_TOOL_H
#define CLEAVE_TOOL_H
#include "render.h"

/* The device that opens clefts, as its bearer sees it: pictures rendered in
 * advance by tools/gen_tool.py, each kept in several shades of light. */

#define TOOL_W 160
#define TOOL_H 136
#define TOOL_RUNS 5                  /* covered stretches in a row, at most */
#define TOOL_SHADES 5

/* The pictures: at rest with a teal or an amber stone, firing either, holding a
 * box; and the hand without the device, hanging and reaching for something. */
#define TOOL_REST 0
#define TOOL_FIRE 2
#define TOOL_HOLD 4
#define TOOL_BARE 5
#define TOOL_REACH 6
#define TOOL_PICTURES 7

/* Reserve memory and read the file. Returns the number of jobs tool_prepare
 * has to do before anything is drawn, or -1. */
int tool_init(void);
void tool_prepare(int job);

/* For the raster: a picture (its number * TOOL_SHADES + shade), and for each
 * of its rows TOOL_RUNS pairs of first and end column. The widest is the first;
 * equal ones at the end mean nothing. */
unsigned short* tool_picture(int which);
unsigned char* tool_runs(int which);

/* The little display on the wrist in all pictures: where it is in them, and row y
 * of a number from -9 to 999 as it shows it, a bit for each of WRIST_W pixels,
 * the leftmost the highest. */
#define WRIST_X 40
#define WRIST_Y 85
#define WRIST_W 14
#define WRIST_H 10
int tool_wrist(int number, int y);

/* Forget how it was moving, for a new chamber. */
void tool_reset(void);

/* Follow the player's motion by one tick. While tool_down is 1 the hand hangs
 * out of the picture. */
extern int tool_down;
void tool_tick(void);

/* Put it into a picture; seen says whether it belongs there. */
void tool_show(struct Frame* f, int seen);

#endif
