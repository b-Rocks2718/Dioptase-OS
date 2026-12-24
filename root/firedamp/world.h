#ifndef FIREDAMP_WORLD_H
#define FIREDAMP_WORLD_H
#include "cell.h"

/* The grid of cells and what is known about it. All of it is shared memory.
 * While a stratum is being played only the simulation's process writes cells
 * (sim.h); everybody else reads them, and asks for changes with edits
 * (edit.h). A reader can catch a grain on its way from one cell to the next
 * and see it twice or not at all, which does no harm to a picture or a
 * collision. */

/* Cells looked at together. Light, sight and the map work on blocks. */
#define BLOCK 4
#define BLOCK_SHIFT 2
#define BLOCKS_W 512
#define BLOCKS_SHIFT 9
#define BLOCKS_H_MAX 384             /* WORLD_H_MAX / BLOCK */
#define BLOCKS_ALL 196608            /* BLOCKS_W * BLOCKS_H_MAX */
#define BLOCKS_BEYOND 16             /* rows of solid blocks above and below the world */

/* Words of wake bits per row of cells, and in all. */
#define WAKE_W 64
#define WAKE_SHIFT 6
#define WAKE_WORDS 98304

/* What a block stands for: how much of it blocks light in bits 27-31 (0 to 16),
 * and the light it gives off, 9 bits each of red, green and blue. It is the sum
 * of world_gives over its 16 cells and of what the wall behind them gives. */
#define BLOCK_SOLIDITY(b) ((unsigned)(b) >> 27)
#define BLOCK_SHINES(b) ((b) & 0x7FFFFFF)
#define BLOCK_SOLID 0x80000000u      /* 16, and no shine */

/* What there is to know about the world besides its cells. Shared memory. */
struct World {
  int height;                        /* rows of cells in use */
  int now;                           /* which of the two maps of wake bits is being worked off */
  int tick;                          /* steps simulated */
  unsigned random;                   /* the simulation's random numbers */
};

extern struct World* world;
extern unsigned short* world_cells;  /* WORLD_W per row */
extern unsigned short* world_wall;   /* the same: colours of the wall behind; 0 is a hole in it */
extern unsigned* world_wake[2];      /* a bit per cell: look at it in the coming step */
extern unsigned* world_blocks;       /* BLOCKS_W per row */
extern unsigned* world_base;         /* the same: what the wall gives to a block */
extern unsigned* world_gives;        /* by colour: one cell's part of its block */

/* Reserve the memory. Returns 0 or -1. */
int world_init(void);

/* Begin a new world of so many rows of cells, all at rest. What its cells and
 * its wall are is left to who builds it: also the rim of BEDROCK. */
void world_open(int height);

/* The same, filled with one cell and with one colour of the wall, inside the rim. */
void world_clear(int height, int cell, int wall);

/* The cell at a place, BEDROCK outside the world. */
int world_at(int x, int y);

/* Put a cell and wake it and its neighbours. For building a world, before it
 * is played; while it is played see edit.h. */
void world_put(int x, int y, int cell);

/* Wake a place and its eight neighbours. */
void world_touch(int x, int y);

/* Add up the blocks touched by this rectangle of cells, or by all of them. */
void world_sum(int x0, int y0, int x1, int y1);
void world_sum_all(void);

/* Work out what glowing places in the wall give to the blocks in front, where
 * no solid covers them, for rows y0 up to y1, multiples of BLOCK. Once per stratum,
 * before the blocks are added up. */
void world_sum_wall(int y0, int y1);

#endif
