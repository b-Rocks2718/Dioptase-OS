#ifndef CLEAVE_MODELS_H
#define CLEAVE_MODELS_H
#include "render.h"
#include "pics.h"

/* Turning solid shapes into polygons of the display list. A shape is made of
 * blocks given in axes of its own (struct Place). It is drawn once for every
 * view that can see it:
 *
 *   mask = model_seen(lo, hi, more);
 *   model_place(&place, light);
 *   for each view v in mask: model_enter(v), then model_block(...) and friends
 *
 * Runs in the main process after scene_build. Lengths are Q16 metres. */

/* How a side of a block looks: the number of a picture (PIC_*), or a colour (0x0BGR)
 * wrapped in one of these. Glowing sides are added to what is behind them. */
#define SKIN_NONE -1
#define SKIN_FLAT(c) (65536 + (c))   /* lit by the chamber */
#define SKIN_LAMP(c) (131072 + (c))  /* always this colour */
#define SKIN_GLOW(c) (196608 + (c))
#define SKIN_SHADOW 262144           /* darkens what is behind it */
#define SKIN_FLIP 524288             /* picture mirrored left to right */
#define SKIN_SHINE 1048576           /* picture at full light */

/* Where a shape is, its own x, y and z axes in the world (Q30), and how large:
 * its lengths are 2^scale times as long in the world. */
struct Place {
  int pos[3];
  int scale;
  int turned;                        /* 0 if the axes are the world's */
  int m[3][3];
};

/* Load the pictures. Call before forking workers. Returns the number of jobs
 * that models_prepare has to do before anything is drawn, or -1. */
int models_init(void);
void models_prepare(int job);

/* Bracket the drawing of all shapes for one picture. */
void models_begin(struct Frame* f);
void models_end(void);

/* Fill in a place: standing upright for somebody for whom `up` is up, its x axis
 * along yaw as in struct Player; or with its x and z axes along two of the
 * directions 0..5. */
void place_stand(struct Place* p, int* pos, int up, int yaw, int scale);
void place_axes(struct Place* p, int* pos, int xdir, int zdir, int scale);

/* The world position of a point given in a place's own axes. */
void place_point(struct Place* p, int x, int y, int z, int* out);
/* Tilt a place about its own y axis: x moves down by angle. */
void place_pitch(struct Place* p, int angle);

/* Light at a point from the six directions, r g b of 0..255. */
void model_probe(int* at, int light[][3]);

/* What the following blocks belong to, and the light on it. Neither is copied:
 * both must stay as they are until the last block is drawn. */
void model_place(struct Place* p, int light[][3]);

/* The same thing on the far side of cleft `which`. */
void model_warp(int which);

/* Keep only what is in front of cleft `which`; -1 for everything. */
void model_clip(int which);

/* Views (bit v) that may show some of a box of space, which is in the world and
 * in one slot. What is drawn until the next call may stick out of the box by
 * `more` on every side, but no further: where a view shows all of that, nothing
 * gets clipped. Call model_clip() first. */
int model_seen(int* lo, int* hi, int more);

/* Draw the next blocks in this view. */
void model_enter(int view);

/* A block from lo to hi with six skins, sides +x -x +y -y +z -z. */
void model_block(int* lo, int* hi, int* skin);

/* A flat convex polygon in the plane x = at, seen from +x, its n corners
 * (y, z) counterclockwise. A picture is stretched over (y0, z0)..(y1, z1). */
void model_flat(int at, int corner[][2], int n, int skin, int* frame);

/* Bands in the plane x = at between outlines of n corners, one inside the
 * other: outline r is pts[r*n ..]. Band r, outside of outline r, has skin[r],
 * and on the sides given by the bits of `which` it has other[r]. No pictures. */
#define MAX_RING_POINTS 40
void model_rings(int at, int pts[][2], int n, int nrings, int* skin, int* other, int which);

/* A small square of light that always faces the viewer, in every view that is
 * not too far from it. */
void model_spark(int* pos, int half, int color);

#endif
