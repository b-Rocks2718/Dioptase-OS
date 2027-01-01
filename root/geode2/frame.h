#ifndef FRAME_H
#define FRAME_H
#include "geo.h"

/* Everything a picture is made from besides the world: filled in by the game while
 * the picture before is being drawn, then handed to the crew (crew.h). It lies in
 * shared memory; there are two. */

/* A model to be drawn (model.c): which, in which pose, where the point between its
 * feet is, and how it is turned. */
#define DRAWN_MODELS 96
struct ModelDraw {
  short model;
  short pose;
  int x;
  int y;
  int z;
  short yaw;
  unsigned char hue;                 /* of the light on it; HUE_OWN: as the world has it there */
  unsigned char bright;              /* more light than there is, 0..255 */
};
#define HUE_OWN 255
#define HUE_FLASH 254                /* it has just been hit: almost white */

/* A small light, a spark, a drop: a square of `size` pixels at one block's distance,
 * at least one pixel. */
#define SPOTS_MAX 512
struct Spot {
  int x;
  int y;
  int z;
  short size;                        /* in 1/16 of a block */
  short colour;                      /* 0x0BGR */
  short glow;                        /* 0: covers what is there; else it is added, in eight steps */
  short over;                        /* 1: nothing hides it; SPOT_THING: a picture instead of a light */
};
#define SPOT_STREAK 3                /* a drop on its way: a line of light, `size` high */
#define SPOT_THING 2                 /* the item `colour` as one sees it in the pack, upright, always */
                                     /* turned to the eye; `glow` eighths of light fall on it */

/* Something that lies flat over the picture. */
#define FLATS_MAX 320
struct Flat {
  short kind;                        /* FLAT_* */
  short what;                        /* the icon */
  short x;
  short y;
  short w;                           /* of a rectangle */
  short h;
  short colour;
  short fade;                        /* 0 all there .. 8 not at all */
};
#define FLAT_ICON 0
#define FLAT_BOX 1                   /* a rectangle of one colour */
#define FLAT_DIM 2                   /* a rectangle in which the picture is darker, by `fade` eighths left */
#define FLAT_ICON_DARK 3             /* an icon in one colour */
#define FLAT_CUBE 4                  /* a block, `what`, as a small cube of 14 x 16 pixels */
#define FLAT_HELD 5                  /* a picture of held.h, darker by `fade` eighths */
#define FLAT_PAGE 6                  /* a picture of book_data.h, from g_book */
/* Those of the sandbox (s_item.c). */
#define FLAT_THING 7                 /* an item, `what`, 16 x 16, with a number, `colour`, if that is over 1 */
#define FLAT_SIGN 8                  /* a picture of s_icons.h */
#define FLAT_GLASS 9                 /* a pane of dark glass, on which everything else lies */
#define FLAT_CELLS 10                /* `w` by `h` places for things on it, `what` pixels from one to the next */
#define FLAT_SAND_HELD 12            /* s_held.h, colour is the grade, 1..5 */
#define FLAT_IN_PALM 13              /* the 16-pixel item at twice its belt size */
#define FLAT_CANVAS 11               /* picture number `what` of those of this size in g_canvas; */
                                     /* with a `colour` only its outline, in that */

/* A body made of blocks (body.h): which, and where it is in this picture. */
#define DRAWN_BODIES 48
struct BodyDraw {
  int which;                         /* body index, or minus a block type for a carried cube */
  int x;
  int y;
  int z;
  int yaw;                           /* 4096 to the turn */
  int flash;                         /* 1: almost white, for a cube that has just been hit */
};

/* Behind the glass of a page nobody needs the world anew in every picture. With STILL_KEEP it is
 * drawn and kept before the flat things come; with STILL_AGAIN what was kept is there again. */
#define STILL_KEEP 1
#define STILL_AGAIN 2
struct Frame {
  struct Camera cam;
  int detail;                        /* sharing step set by the main process before posting */
  struct View* view;
  int models;
  int bodies;
  int spots;
  int flats;
  int dark;                          /* the whole picture fades: 0 as it is .. 16 black */
  int white;                         /* or to white */
  int still;                         /* a page covers most of it: STILL_* */
  int box;                           /* 1: the edges of the block at box_x .. are drawn; 2 + a direction: */
                                     /* those of its side there are thicker, where a block would be put */
  int box_x;
  int box_y;
  int box_z;
  struct ModelDraw model[DRAWN_MODELS];
  struct BodyDraw body[DRAWN_BODIES];
  struct Spot spot[SPOTS_MAX];
  struct Flat flat[FLATS_MAX];
};

/* model.c */
int models_load(char* path);
/* Small pictures of models for pages: fill a grid of voxels from one (0, or -1), or get an empty
 * one to fill, [(y * d + z) * w + x], at most 48 each way; then look at it, some rows at a time.
 * SKY_BIT where there is nothing. */
int model_to_grid(int model, int pose);
unsigned char* model_grid(int w, int d, int h);
void model_look(unsigned short* out, int w, int h, int row0, int row1);
/* After render_begin: sort out which models this picture shows. */
void models_begin(struct Frame* f);
/* Draw them into the columns of a piece of work, behind and before what is there. */
void models_item(int item);

/* Room for pictures that are made while one plays, 0x0BGR, shared by all processes. */
#define CANVAS_PIXELS 75520          /* as many as the whole picture has */
extern unsigned short* g_canvas;

/* overlay.c: spots and flat things, in rows [row0, row1) of the picture. */
int overlay_init(void);
void overlay_begin(struct Frame* f);
void overlay_rows(struct Frame* f, unsigned short* out, int row0, int row1);
/* The same with STILL_AGAIN, instead of the world and all. */
void overlay_still(struct Frame* f, unsigned short* out, int row0, int row1);

#endif
