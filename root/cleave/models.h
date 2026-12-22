#ifndef CLEAVE_MODELS_H
#define CLEAVE_MODELS_H
#include "render.h"

/* Turning solid shapes into polygons of the display list. A shape is made of
 * blocks given in axes of its own (struct Place). It is drawn once for every
 * view that can see it:
 *
 *   mask = model_seen(lo, hi, more);
 *   model_place(&place, light);
 *   for each view v in mask: model_enter(v), then model_block(...) and friends
 *
 * Runs in the main process after scene_build. Lengths are Q16 metres. */

/* Pictures of data/things.dat, in the order tools/gen_things.py draws them. */
#define PIC_CUBE 0
#define PIC_CUBE_ON 1
#define PIC_PRISM 2
#define PIC_PRISM_FRONT 3
#define PIC_DOOR 4
#define PIC_DOOR_EDGE 5
#define PIC_BUTTON 6
#define PIC_BUTTON_ON 7
#define PIC_METAL 8
#define PIC_LIFT 9
#define PIC_EMITTER 10
#define PIC_RECEIVER 11
#define PIC_RECEIVER_ON 12
#define PIC_SHELL 13
#define PIC_GEM 14
#define PIC_GEM_TIP 15
#define PIC_PAD 16                   /* 4 frames */
#define PIC_FIELD 20                 /* 8 frames; from here on they shine by themselves */
#define PIC_BUS 28                   /* 8 frames */
#define PIC_MEMBRANE 36              /* 4 frames for each cleft */
#define PIC_COUNT 44

/* How a side of a block looks: the number of a picture, or a colour (0x0BGR)
 * wrapped in one of these. Glowing sides are added to what is behind them. */
#define SKIN_NONE -1
#define SKIN_FLAT(c) (65536 + (c))   /* lit by the chamber */
#define SKIN_LAMP(c) (131072 + (c))  /* always this colour */
#define SKIN_GLOW(c) (196608 + (c))
#define SKIN_SHADOW 262144           /* darkens what is behind it */
#define SKIN_FLIP 524288             /* picture mirrored left to right */
#define SKIN_SHINE 1048576           /* picture at full light */

/* Where a shape is, and its own x, y and z axes in the world (Q30). */
struct Place {
  int pos[3];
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

/* Fill in a place: upright and turned by yaw, or with its x and z axes along
 * two of the directions 0..5. */
void place_yaw(struct Place* p, int x, int y, int z, int yaw);
void place_axes(struct Place* p, int* pos, int xdir, int zdir);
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

/* Views (bit v) that may show some of a box of space. What is drawn until the
 * next call may stick out of the box by `more` on every side, but no further:
 * where a view shows all of that, nothing gets clipped. Call model_clip()
 * first. */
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
