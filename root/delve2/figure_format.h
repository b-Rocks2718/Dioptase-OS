#ifndef FIGURE_FORMAT_H
#define FIGURE_FORMAT_H

/* The binary file of a figure, data/NAME.fig: creatures, people, things, the staff in
 * one's hand. Written by tools/figures.py on the development machine, mapped by the
 * game and used where it lies. Little endian, half words at even addresses, words at
 * multiples of four.
 *
 * A figure stands on z = 0, looks along +x, y is to its left, z up; lengths are units,
 * 256 to the metre. There is no skeleton in it: a pose is the place of every corner,
 * and the game glides from pose to pose. */

#define FIG_MAGIC 0x47494644         /* "DFIG" */
#define FIG_VERSION 1

/* Header at byte zero of a figure file: table counts, byte offsets, skin size, and bounding dimensions. */
struct FigHeader {
  int magic;
  int version;
  int bytes;
  int nvert;                         /* corners, at most FIG_VERTS */
  int ntri;                          /* triangles, at most FIG_TRIS */
  int nframe;                        /* poses of all movements, one after the other */
  int nanim;
  int ntag;
  int at_tris;
  int at_frames;                     /* nframe times nvert words */
  int at_normals;                    /* nframe times nvert bytes, rows padded to words */
  int at_anims;
  int at_tags;                       /* nframe times ntag times struct FigSpot */
  int at_tag_names;                  /* words: offsets of names */
  int at_names;                      /* zero-ended strings */
  int at_skin;                       /* a picture as in data/pictures.tex, on a page of its own */
  int skin_log2;                     /* 7: 128 x 128 texels, 6: 64 x 64 */
  int step;                          /* length of one step of a packed coordinate, units in 16.16 */
  int org[3];                        /* units: where packed 0, 0, 0 is */
  int radius;                        /* units: round the middle axis, for running into it */
  int height;                        /* units */
  int reach;                         /* units: no corner of any pose is farther from (0, 0, height / 2) */
  int spare[6];
};

#define FIG_VERTS 900
#define FIG_TRIS 1200

/* A corner of a pose, packed: x in bits 0..9, y in 10..19, z in 20..31, in steps from
 * org. */

/* Its normal: a number of the table fig_normal (figure_normals.h, 162 directions). */

struct FigTri {
  short a;                           /* corners, clockwise as one looks at it */
  short b;
  short c;
  short flags;                       /* TRI_* */
  unsigned char ua;                  /* texels of the skin */
  unsigned char va;
  unsigned char ub;
  unsigned char vb;
  unsigned char uc;
  unsigned char vc;
  unsigned char part;                /* which part of the body, for falling to pieces */
  unsigned char spare;
};
#define TRI_BOTH 1                   /* seen from both sides */
#define TRI_CLEAR 2                  /* texels of colour 0 are holes */

struct FigAnim {
  int name;                          /* offset */
  short frame;                       /* first pose */
  short count;
  short ticks;                       /* 60ths of a second from pose to pose */
  short flags;                       /* ANIM_* */
  short event[4];                    /* pose numbers within the movement at which something happens
                                        (a foot falls, a blow lands), or -1 */
};
#define ANIM_LOOP 1                  /* after the last pose comes the first */

/* Where a named spot of the body is in a pose, and where it points (2.14). */
struct FigSpot {
  short x;
  short y;
  short z;
  short dx;
  short dy;
  short dz;
};

#endif
