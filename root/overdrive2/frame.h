#ifndef FRAME_H
#define FRAME_H
#include "draw.h"

/* Everything a picture is made from: filled in by the game while the picture before is being
 * drawn, then handed to the crew (crew.h). There are two, in shared memory. */

struct FigHeader;
struct FigAnim;

#define DRAWN_FIGURES 64
/* A figure to be drawn (figure.c). */
struct FigureDraw {
  short fig;                         /* FIG_* of figures.h */
  short pose;                        /* two poses and how far from one to the other, 0..256 */
  short pose2;
  short mix;
  int x;                             /* its origin, 16.16 m */
  int y;
  int z;
  short ahead[3];                    /* its axes in the world, 2.14 */
  short right[3];
  short up[3];
  short scale;                       /* 256 as made */
  struct Tint light;                 /* what falls on all of it */
  short paint;                       /* 0x0BGR for the colours of the skin that are paint, -1: as made */
  unsigned char look;                /* LOOK_* */
  unsigned char much;                /* of that look, 0..255 */
  short tint;                        /* 0x0BGR, for looks that need one */
  short shine;                       /* 0..256: how much the paint mirrors lamps and sky */
  unsigned lamps;                    /* bits: which of its own lamps burn (figure's lamp tags in order) */
  unsigned parts;                    /* add to default_parts, or replace with FIG_PARTS_EXPLICIT */
};
#define LOOK_PLAIN 0
#define LOOK_TINTED 1                /* mixed with the tint */
#define LOOK_GHOST 2                 /* pale light one sees through */
#define LOOK_NEAR 3                  /* what is before the eye itself: a dashboard, a map in the hand */

#define GLOWS_MAX 420
/* What shines without being lit. */
struct Glow {
  int x;
  int y;
  int z;
  short size;                        /* radius in units */
  short colour;                      /* 0x0BGR, added */
  unsigned char kind;                /* GLOW_* */
  unsigned char over;                /* 1: nothing hides it */
  unsigned char mirrors;             /* leaves a streak on wet ground */
  unsigned char thin;                /* GLOW_SMOKE: how much of it has blown away, 0..16 */
};
#define GLOW_ROUND 0
#define GLOW_SPARK 1                 /* a square, full of its colour */
#define GLOW_DUST 2                  /* a square that covers instead of adding */
#define GLOW_RING 3
#define GLOW_SMOKE 4                 /* a soft round that covers */

#define STROKES_MAX 200
/* A stroke of light between two places: sparks, skid marks, rain, tail lights at speed. */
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

#define FLATS_MAX 640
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
#define FLAT_FULL 0x1000             /* or-ed to an icon's colour: every point of it gets just that one, however
                                        dark it was drawn (ink, over a picture instead of on paper) */
#define FLAT_BOX 1
#define FLAT_DIM 2                   /* a rectangle in which the picture gets darker */
#define FLAT_ADD 3                   /* an icon whose colours are added */
#define FLAT_SHEET 4                 /* g_sheet, y rows further down */
#define FLAT_PHOTO 5                 /* a photograph (photo.h): `what` its number, w how large, 1 or 2 */
#define FLAT_GLASS 6                 /* dark glass: `what` its own colour (no channel above 14), `colour` the line above it, 0:
                                        none; fade 1: its sides lean */
#define FLAT_GAUGE 7                 /* a leaning bar: w its width and GAUGE_NOTCH(pixels), `what` how many pixels are full,
                                        `fade` up to where it was full a moment ago */
#define GAUGE_NOTCH(n) ((n) << 10)
#define FLAT_PLAN 8                  /* g_plan */

/* The plan of a lap, PLAN_SIDE pixels square, 0x0BGR, 0xF000 where one sees through: painted by the game when a track is
 * opened, before a picture shows it. */
#define PLAN_SIDE 56
extern unsigned short* g_plan;

/* A sheet as large as the picture, a byte for every point: what the road map draws on its
 * paper by itself. It lies in memory that all processes share. */
extern unsigned char* g_sheet;

/* The photographs that have been taken (photo.c), a quarter of the picture each way, one after the other,
 * 0x0BGR; shared, too. */
#define PHOTOS 8
#define PHOTO_WIDE 80
#define PHOTO_HIGH 59
extern unsigned short* g_album;
int flats_init(void);

/* The game places an ordinary backward-facing camera at the tail, with
 * both ahead and right reversed. The glass reverses the image. Figures
 * from first onwards share their poses and lamp states with the road. */
#define MIRROR_W 104
#define MIRROR_H 22
#define MIRROR_X ((VIEW_W-MIRROR_W)/2)
#define MIRROR_Y 24                  /* ICON_MIRROR at (104,20), four-pixel rim */
#define MIRROR_FOCAL 72
struct Mirror {
  int on;
  int first;                         /* skip the player's figure when present */
  struct Camera eye;
};

#define EFFORT_FULL 8

/* Everything for one picture. */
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
  int edges;                         /* 0..256: how dark the edges of the picture are */
  int crackle;                       /* 0..256: how torn it is */
  unsigned char effort_most;         /* game pins presentation scenes at full detail */
  unsigned char reduction;           /* crew selects 0..EFFORT_FULL, zero for fixtures */
  short dust;                        /* 0..16: windblown sand in the air */
  short wind;                        /* horizontal drift in sixteenths of a pixel per beat */
  struct Mirror mirror;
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
/* Where a named spot of a pose is, in units from its origin, before turning. */
void figure_spot(int fig, int pose, int tag, int* at, int* dir);
/* Draw the figures of a frame into this process's band. near: only what is before the eye
 * itself, or only all the others. */
void figures_draw(struct Frame* f, int row0, int row1, int near);

/* glow.c */
int glow_init(void);
/* Glows, strokes. */
void glows_draw(struct Frame* f, int row0, int row1);

/* flat.c: icons and all that lies over the picture. */
int icons_load(char* path);
int icon_width(int what);
void flats_draw(struct Frame* f, int row0, int row1);

/* picture.c: one band of a frame, from the clean slate to the last icon. */
int picture_init(void);
void picture_draw(struct Frame* f, int row0, int row1);

#endif
