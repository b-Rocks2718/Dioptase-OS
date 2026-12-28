#ifndef FRAME_H
#define FRAME_H
/* Everything one picture is made from: filled in by the game between crew_frame and crew_draw, then drawn by all
 * processes. It lies in shared memory; pointers it refers to must be shared as well. */
#include "view.h"
#include "icons.h"

struct FigHeader;
struct FigAnim;

#define DRAWN_FIGURES 96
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
  short paint;                       /* 0x0BGR for the colours of the skin that are paint, -1: as made */
  unsigned char look;                /* LOOK_* */
  unsigned char much;                /* of that look, 0..255 */
  short tint;                        /* 0x0BGR, for looks that need one */
  short shine;                       /* 0..256: how much it mirrors sun and sky */
  unsigned lamps;                    /* bits: which of its own lamps burn (figure's lamp tags in order) */
  unsigned parts;                    /* add to default_parts, or replace with FIG_PARTS_EXPLICIT */
  unsigned char casts;               /* 1: a shadow on the land, CAST_OURS: our own plane, whose shadow is always
                                        true to shape and which never loses faces */
  unsigned char spare[3];
};
#define CAST_OURS 2
#define LOOK_PLAIN 0
#define LOOK_TINTED 1                /* mixed with the tint */
#define LOOK_GHOST 2                 /* pale light one sees through */
#define LOOK_GLASS 3                 /* all of it mixes with what is behind: tint, much */
#define LOOK_NEAR 4                  /* what is before the eye itself */

#define GLOWS_MAX 400
/* What shines without being lit, and what floats: 16.16 m, `size` a radius in units of 1/256 m. */
struct Glow {
  int x;
  int y;
  int z;
  short size;
  short colour;                      /* 0x0BGR */
  unsigned char kind;                /* GLOW_* */
  unsigned char over;                /* 1: nothing hides it */
  unsigned char thin;                /* GLOW_PUFF: how much of it has blown away, 0..16 */
  unsigned char spare;
};
#define GLOW_ROUND 0                 /* light, added */
#define GLOW_SPARK 1                 /* a square, full of its colour, added */
#define GLOW_GRAIN 2                 /* a square that covers instead: sand, drops, small people */
#define GLOW_RING 3
#define GLOW_PUFF 4                  /* a soft round that covers: a cloud of sand, spray, smoke; its colour is lit by
                                        the hour */

#define STROKES_MAX 480
/* A line in space: trails of light, wind, spray, ropes, the ring where a bomb will land. Two ends with a width each. */
struct Stroke {
  int x0;
  int y0;
  int z0;
  int x1;
  int y1;
  int z1;
  short size0;                       /* half its width in units, at each end */
  short size1;
  short colour;                      /* 0x0BGR */
  unsigned char kind;                /* STROKE_* */
  unsigned char thin;                /* 0 all there .. 16 not at all */
};
#define STROKE_LIGHT 0               /* added */
#define STROKE_COVERS 1              /* hides what is behind it */
#define STROKE_LIT 2                 /* the same, and its colour is lit by sun and sky */
#define STROKE_OVER 4                /* or-ed to it: nothing hides it */

#define CASTS_MAX 8
/* A shadow on the land that is a picture (casts.dat), not a figure: as if a sheet stood in the light. */
struct Cast {
  short what;                        /* CAST_* */
  short dark;                        /* 0..256: how much of the sun it takes away */
  int x;                             /* the place in the air that the picture's middle hangs at, 16.16 m */
  int y;
  int z;
  int wide;                          /* metres its 128 texels cover, at right angles to the light */
  int turn;                          /* about the light, 65536 to the turn */
  int stretch;                       /* 256: as it is; more: longer on the ground, as under a lower sun */
  int soft;                          /* 0 sharp .. 256 only a stain */
};
#define CAST_ROUND 0                 /* a soft round stain */

#define FLATS_MAX 512                /* map marks or two layers of every letter on the keys page */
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
#define FLAT_FULL 0x1000             /* or-ed to an icon's colour: every point of it gets just that one, however dark it
                                        was drawn */
#define FLAT_BOX 1
#define FLAT_DIM 2                   /* a rectangle in which the picture gets darker */
#define FLAT_ADD 3                   /* an icon whose colours are added */
#define FLAT_SHEET 4                 /* g_sheet, y rows further down */
#define FLAT_PHOTO 5                 /* a photograph (photo.h): `what` its number, w how large, 1 or 2 */
#define FLAT_GLASS 6                 /* a pane of dark glass: `what` GLASS_* and GLASS_CUT(pixels), `colour` its rim, 0: none */
#define GLASS_TL 1                   /* which corners are cut off */
#define GLASS_TR 2
#define GLASS_BR 4
#define GLASS_BL 8
#define GLASS_CUT(n) ((n) << 4)      /* by how much, 1..31 */
#define GLASS_DEEP 512               /* one sees less through it: for pages */
#define GLASS_RED 1024               /* an alarm */
#define GLASS_LIT 2048               /* the line that is chosen */
#define FLAT_GAUGE 7                 /* a leaning bar: w its width and GAUGE_PITCH(notch), `what` how many pixels are full,
                                        `fade` up to where it was full a moment ago */
#define GAUGE_PITCH(n) ((n) << 10)

/* A sheet as large as the picture, 0x0BGR for every point, 0xF000 where one sees through: the map draws itself there.
 * It lies in memory that all processes share. */
extern unsigned short* g_sheet;

/* Time counts beats at 60 Hz. Set reset on a cut, including the first view. */
struct Frame {
  struct Camera cam;
  struct Hour hour;
  int time;
  int reset;
  int figures;
  int glows;
  int strokes;
  int casts;
  int flats;
  int fade;                          /* the whole picture: 0 as it is .. 16 all of fade_to */
  int fade_to;                       /* 0x0BGR */
  int tint;                          /* and a veil: 0x0BGR, tint_by sixteenths */
  int tint_by;
  int edges;                         /* 0..256: how dark the edges of the picture are */
  int under;                         /* 0: the eye is in the air; else how deep under water, 16.16 m */
  int wobble;                        /* 0..256: hot air, a blast */
  int rush;                          /* 0..256: how fast one is */
  int effort_most;                   /* 1: full detail for this scene */
  int covered;                       /* 1: a page covers the whole picture: land and sky are only got ready behind it */
  struct FigureDraw figure[DRAWN_FIGURES];
  struct Glow glow[GLOWS_MAX];
  struct Stroke stroke[STROKES_MAX];
  struct Cast cast[CASTS_MAX];
  struct Flat flat[FLATS_MAX];
};

/* Select 0 or 1 locally after figures_load. Before any selection all
 * processes use 0. The parent may prepare only a bank whose previous
 * readers have finished. Workers select the published bank before
 * reading its shadows or drawing a band. No barrier is implicit. */
void picture_bank(int slot);

/* Prepare once with stable terrain light before the rays. Draw disjoint
 * half-open row bands after the warp. See crew.c for publication barriers. */
void picture_prepare(struct Frame* f);
void picture_draw(struct Frame* f, int first, int last);

/* Add a shaft and its lamp to a frame before publication. World
 * positions are 16.16 metres. Ignore excess lights if the pools fill. */
void sky_searchlight(struct Frame* f, int x, int y, int z, int tx, int ty, int tz);

/* figure.c */
int figures_load(void);
/* The file of a figure, loaded when first asked for; NULL if there is none. */
struct FigHeader* figure_file(int fig);
struct FigAnim* figure_anim(int fig, int anim);
/* Where a named spot of a pose is, in units from its origin, before turning. */
void figure_spot(int fig, int pose, int tag, int* at, int* dir);

/* flat.c: icons and all that lies over the picture. */
int icons_load(char* path);
int icon_width(int what);

#endif
