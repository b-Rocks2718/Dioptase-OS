#ifndef FORGE_H
#define FORGE_H
#include "fly.h"

/* What explosions do to the land (forge.c). */

#define BED_HALF 9                 /* metres: half the width of a trench's bed */
#define LOAD_BASE 24000              /* a bomb's crater, height units (1/32 m) times cells */
#define RISE_MOST 74                 /* metres the land can come up at once */

int forge_init(void);
void forge_open(void);
/* A stretch of a trench: at a place, 16.16 m, its bed at a height over the datum, in a direction, from `back` metres behind
 * to `ahead` metres before it. Its bed falls 1 in 60. How much has gone, height units times cells. */
int forge_dig(int x, int y, int bed, int yaw, int back, int ahead);
/* A bank of rubble comes up across a direction, `half` metres to each side, to a height over the datum, within so many beats:
 * a rock arch that has come down. */
void forge_wall(int x, int y, int yaw, int half, int top, int beats);
/* What has been raised comes up over some beats; call it with every beat. */
void forge_beat(void);

/* Earth that comes down at a place: a heap, or a crater with a rim if it is fast (16.16 m a beat). `load` in
 * units times cells. Returns the cover it has hit. */
int forge_lump(int x, int y, int load, int speed);
/* Dig a round hollow with a rim, metres. */
void forge_bowl(int x, int y, int radius, int depth);
/* Ground that only a bomb breaks: turn it into its rubble within a radius (metres). How many cells. */
int forge_break(int x, int y, int radius);

#endif
