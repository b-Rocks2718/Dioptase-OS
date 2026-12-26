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
  short over;                        /* 1: nothing hides it */
};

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

/* A body made of blocks (body.h): which, and where it is in this picture. */
#define DRAWN_BODIES 6
struct BodyDraw {
  int which;                         /* body index, or minus a block type for a carried cube */
  int x;
  int y;
  int z;
  int yaw;                           /* 4096 to the turn */
};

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
/* After render_begin: sort out which models this picture shows. */
void models_begin(struct Frame* f);
/* Draw them into the columns of a piece of work, behind and before what is there. */
void models_item(int item);

/* overlay.c: spots and flat things, in rows [row0, row1) of the picture. */
int overlay_init(void);
void overlay_begin(struct Frame* f);
void overlay_rows(struct Frame* f, unsigned short* out, int row0, int row1);

#endif
