#ifndef CLEAVE_LEVEL_H
#define CLEAVE_LEVEL_H
#include "level_format.h"

/* The regions that are in memory: the one the player is in and up to two that
 * can be seen or entered from it. Each has a slot of shared memory and a stretch
 * of the world to itself: that of slot k begins 256 k metres east of the origin,
 * so a position tells which region it is in. */

#define SLOTS 3
#define SLOT_CELLS 256
#define SLOT_OF(x) ((x) >> 24)       /* of a position, Q16 metres */
#define SLOT_X0(k) ((k) << 24)
#define LEVEL_MAX_BYTES 1572864

/* One of the places in memory for a region, with pointers into what was read. */
struct Slot {
  int region;                        /* number of the region in it (regions.h), or -1 */
  int x0;                            /* its first column of cells */
  int nx;                            /* 0 while it is empty */
  int ny;
  int nz;
  struct LevelHeader* h;
  unsigned short* cells;
  unsigned short* probe_at;
  struct LevelBox* boxes;
  struct LevelSurface* surfs;
  unsigned char* probes;             /* those that belong to the lamps that are on */
  int lamps;                         /* 1: the second set, see surf_relight */
  char* mip[4];                      /* row 0 of each level of its atlas, see surf.h */
  struct LevelEntity* ents;
  struct LevelDecal* decals;
  struct LevelLink* links;
};
extern struct Slot* slots;           /* shared by all processes */

/* Boxes further east than this in a slot are not part of the region: the one
 * with the sky painted on it. */
#define SKY_CELL 240

/* What is on side d of a box: a wall, or 0 where all of it is open. */
#define BOX_SURF(b, d) ((struct LevelSurface*)(b)->surf[d])
#define BOX_OPENS(b) ((struct LevelOpening*)(b)->open0)
#define OPEN_TO(o) ((struct LevelBox*)(o)->to)

/* Reserve the memory. Call once, before forking workers. Returns 0 or -1. */
int level_init(void);

/* Read a region file into slot k, in which nothing may be in use any more.
 * Returns 0, or -1 with a message logged and the slot empty. */
int level_read(int k, int region, char* path);

/* Forget what is in slot k. */
void level_drop(int k);

/* Box containing a point (Q16 metres), or 0 inside a wall. */
struct LevelBox* level_box_at(int x, int y, int z);

/* Box of a cell, or 0 for a solid one; coordinates may lie outside. */
struct LevelBox* level_box(int cx, int cy, int cz);

/* Material on side d of an empty cell, 0 where it is open. */
struct LevelMat* level_wall(int cx, int cy, int cz, int d);

/* Light arriving at a point from direction d (0..5), three bytes r, g, b. */
unsigned char* level_probe(int x, int y, int z, int d);

#endif
