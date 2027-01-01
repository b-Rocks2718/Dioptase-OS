#ifndef S_BUILD_H
#define S_BUILD_H
#include "game.h"

/* Hands for large things: s_build.c. */

/* A tick: 1 if the two buttons belong to one of these hands and not to the usual one. */
int build_tick(struct Input* in);
/* The usual hand has changed a block: so that it can be taken back as well. */
void build_noted(int x, int y, int z, int before);
/* The same for something in two halves, a door or a bed: both come back together. */
void build_noted_both(int x, int y, int z, int before, int* other, int before_other);
void build_draw(struct Frame* f);
/* The edges of a box of the window, seen through everything. */
void build_frame(struct Frame* f, int x, int y, int z, int w, int h, int d, int colour);
void build_shift(int dx, int dz);
void build_clear(void);

#endif
