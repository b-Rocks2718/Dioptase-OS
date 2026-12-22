#ifndef CLEAVE_THINGS_H
#define CLEAVE_THINGS_H
#include "render.h"

/* What everything that moves looks like. */

/* Forget sparks and smoothed light, for a new chamber. */
void things_reset(void);

/* Advance sparks and other decoration by one tick, after world_tick. */
void things_tick(void);

/* Add everything visible to the display list, after scene_build. Set `tool`
 * to show the device in the player's hands, 0 for pictures without a player. */
void things_draw(struct Frame* f, int tool);

/* A burst of n sparks from a point. dir is where they fly, or -1 for all
 * around; color is 0x0BGR. */
void sparks_burst(int* pos, int n, int dir, int color);

/* How loud each of the four idle threads is right now, 0..255: the crystals
 * glow when they speak or sing. */
extern int things_voices[4];

#define COLOR_TEAL 0xBE2
#define COLOR_AMBER 0x29F

#endif
