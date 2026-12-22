#ifndef CLEAVE_LEVEL_H
#define CLEAVE_LEVEL_H
#include "level_format.h"

/* The chamber being played. All of it lives in shared memory; only the main
 * process loads one, while no worker is using the old one. */

#define LEVEL_MAX_BYTES 393216

extern struct LevelHeader* lv;
extern unsigned char* lv_cells;
extern struct LevelBox* lv_boxes;
extern struct LevelOpening* lv_opens;
extern struct LevelSurface* lv_surfs;
extern unsigned char* lv_tiles;
extern unsigned char* lv_light;
extern unsigned char* lv_probes;
extern struct LevelEntity* lv_ents;
extern struct LevelDecal* lv_decals;

/* Reserve the memory. Call once, before forking workers. Returns 0 or -1. */
int level_init(void);

/* Load a chamber file. Returns 0, or -1 with a message logged. */
int level_load(char* path);

/* Point the variables above at the chamber in memory. A worker calls this when
 * told that there is a new one. */
void level_bind(void);

/* Box containing a point (Q16 metres), or -1 inside a wall. */
int level_box_at(int x, int y, int z);

/* Box of a cell, or -1 for a solid one; coordinates may lie outside. */
int level_cell_box(int cx, int cy, int cz);

/* Material on side d of an empty cell, MAT_NONE where it is open. */
int level_wall_mat(int cx, int cy, int cz, int d);

/* Light arriving at a point from direction d (0..5), three bytes r, g, b. */
unsigned char* level_probe(int x, int y, int z, int d);

#endif
