#ifndef LAND_H
#define LAND_H
#include "fx.h"
#include "cover.h"

/* The land: one map of heights, covers and water that everything changes and everything asks: what
 * explodes, the rivers, the wind, the giants, the picture. 2048 x 2048 cells of 4 m, x to the east, y to the
 * north. Beyond its edges the last cells go on for ever.
 *
 * The maps lie in blocks of 32 x 32 cells, so that neighbours share a page: whoever walks through the land
 * needs few TLB entries. One index serves for all of them. */

#define LAND_SIZE 2048
#define LAND_CELLS 4194304
#define LAND_LAST 2047
#define CELL_SHIFT 18                /* 16.16 m to cells */
#define CELL_M 4
/* Heights are stored in 1/32 m above a datum far below the sea. */
#define HEIGHT_PER_M 32
#define HEIGHT(m) ((m) * 32)
#define HEIGHT_TO_FIX(h) ((h) * 2048)
#define FIX_TO_HEIGHT(z) ((z) >> 11)

/* The place of cell x, y (0..2047) in every map. */
#define LAND_AT(x, y) ((((y) & 2016) << 11) | (((x) & 2016) << 5) | (((y) & 31) << 5) | ((x) & 31))

extern unsigned short* g_ground;     /* height of the ground */
extern unsigned short* g_water;      /* how deep the water stands on it, 1/32 m */
extern unsigned char* g_cover;       /* COVER_* */
extern unsigned char* g_damp;        /* 0 dry .. 255 has just been under water */
extern int g_sea;                    /* the sea's level, a height */

/* Reserve the maps in shared memory. 0, or -1. */
int land_init(void);
/* The same, clamped to the land. */
int land_at(int cx, int cy);

/* What stands at a place (16.16 m): the ground, or the water's surface if there is any, smooth between
 * cells; 16.16 m. */
int land_ground(int x, int y);
int land_surface(int x, int y);
/* How the ground rises there to the east and to the north: 256 is 45 degrees. */
void land_slope(int x, int y, int* east, int* north);
int land_cover(int x, int y);

/* Cells x0..x1, y0..y1 (inclusive) have changed: the picture and the light follow (relief.c). */
void land_changed(int x0, int y0, int x1, int y1);
/* Same inclusive cell bounds for changes to the water alone. */
void water_changed(int x0, int y0, int x1, int y1);

/* A byte for each block of 32 x 32 cells: 0 while it is as it always was. Whoever changes ground, cover or water in it sets
 * it to 1; the other values belong to save.c. land_restore() brings all others back. */
extern unsigned char g_dirty[4096];
#define BLOCK_OF(x, y) (((y) >> 5) * 64 + ((x) >> 5))
void land_dirty(int x0, int y0, int x1, int y1);
/* The untouched land again (course.c). Nobody may be working on it: call it before game_begin. */
void land_restore(void);

#endif
