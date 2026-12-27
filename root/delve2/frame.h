#ifndef FRAME_H
#define FRAME_H
#include "draw.h"

/* Everything a picture is made from: filled in by the game while the picture before is being
 * drawn, then handed to the crew (crew.h). There are two, in shared memory. */

struct FigHeader;
struct FigAnim;

#define DRAWN_FIGURES 100
/* A figure to be drawn (figure.c). */
struct FigureDraw {
  short fig;                         /* FIG_* of figures.h */
  short pose;                        /* two poses and how far from one to the other, 0..256 */
  short pose2;
  short mix;
  int x;                             /* the point on the ground it stands on, 16.16 m */
  int y;
  int z;
  int yaw;                           /* 65536 to the turn */
  short tip;                         /* the same, forward and to the right */
  short lean;
  short scale;                       /* 256 as made */
  short zone;
  unsigned light;                    /* what falls on it, as a luxel */
  unsigned char look;                /* LOOK_* */
  unsigned char much;                /* of that look, 0..255 */
  short burst;                       /* ticks since it fell to pieces, 0 whole */
  unsigned tint;                     /* a colour for looks that need one, as a luxel */
};
#define LOOK_PLAIN 0
#define LOOK_TINTED 1                /* mixed with the tint: frozen, burning, struck */
#define LOOK_GHOST 2                 /* pale light one sees through */
#define LOOK_HELD 3                  /* in one's hand: placed in the frame of the eye */

#define GLOWS_MAX 420
/* What shines without being lit: a round glow that is added to the picture; or a spark, a
 * small square. */
struct Glow {
  int x;
  int y;
  int z;
  short size;                        /* radius in units */
  short colour;                      /* 0x0BGR, added */
  unsigned char kind;                /* GLOW_* */
  unsigned char over;                /* 1: nothing hides it; 2: in the frame of the eye */
  short spare;
};
#define GLOW_ROUND 0
#define GLOW_SPARK 1                 /* a square, full of its colour */
#define GLOW_DUST 2                  /* a square that covers instead of adding */
#define GLOW_RING 3

#define STROKES_MAX 160
/* A stroke of light between two places. */
struct Stroke {
  int x0;
  int y0;
  int z0;
  int x1;
  int y1;
  int z1;
  short size;                        /* half its width in units */
  short colour;
  short over;                        /* as in struct Glow */
  short spare;
};
#define STROKE_COVERS 0x4000         /* or-ed to its colour: it hides what is behind it */

#define FLATS_MAX 200
/* Something that lies flat over the picture. */
struct Flat {
  short kind;                        /* FLAT_* */
  short what;                        /* the icon */
  short x;
  short y;
  short w;
  short h;
  short colour;
  short fade;                        /* 0 all there .. 16 not at all */
};
#define FLAT_ICON 0
#define FLAT_BOX 1
#define FLAT_DIM 2                   /* a rectangle in which the picture gets darker */
#define FLAT_ADD 3                   /* an icon whose colours are added */
#define FLAT_SHEET 4                 /* g_sheet, y rows further down */

/* A sheet as large as the picture, a byte for every point: what the book draws on a page by
 * itself (chart.c). It lies in memory that all processes share. */
extern unsigned char* g_sheet;
#define SHEET_DEEP 1                 /* floor of another storey */
#define SHEET_FAINT 2                /* and its outline */
#define SHEET_FLOOR 3                /* floor */
#define SHEET_WATER 4
#define SHEET_CHALK 5                /* the outline of both */
#define SHEET_DOTS 6                 /* where nobody has seen the outline yet */
#define SHEET_GREEN 7
#define SHEET_STAIR 8                /* floor that goes up or down */
int flats_init(void);

/* Complete render snapshot for one picture, filled by the game and read concurrently by worker bands. */
struct Frame {
  struct Scene scene;
  int number;                        /* of the picture */
  int figures;
  int glows;
  int strokes;
  int flats;
  int fade;                          /* the whole picture: 0 as it is .. 16 all of fade_to */
  int fade_to;                       /* 0x0BGR */
  int tint;                          /* and a veil: 0x0BGR added, tint_by sixteenths */
  int tint_by;
  struct FigureDraw figure[DRAWN_FIGURES];
  struct Glow glow[GLOWS_MAX];
  struct Stroke stroke[STROKES_MAX];
  struct Flat flat[FLATS_MAX];
};

/* figure.c */
int figures_load(void);
/* The file of a figure, loaded when first asked for; NULL if there is none. */
struct FigHeader* figure_file(int fig);
struct FigAnim* figure_anim(int fig, int anim);
/* Where a named spot of a pose is, in units from its foot, before turning. */
void figure_spot(int fig, int pose, int tag, int* at, int* dir);
/* Draw the figures of a frame into this process's band. held: only what is in one's hand, or
 * only all the others. */
void figures_draw(struct Frame* f, int row0, int row1, int held);

/* glow.c */
int glow_init(void);
/* Glows, strokes. */
void glows_draw(struct Frame* f, int row0, int row1);

/* flat.c: icons and all that lies over the picture. */
int icons_load(char* path);
int icon_width(int what);
int icon_height(int what);
void flats_draw(struct Frame* f, int row0, int row1);

/* picture.c: all of it, rows row0 .. row1 - 1. */
int picture_init(void);
void picture_draw(struct Frame* f, int row0, int row1);
extern int* g_zone_seen;             /* by zone: the number of the last picture in which it was seen */

#endif
