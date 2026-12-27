#ifndef FIGURE_FORMAT_H
#define FIGURE_FORMAT_H

/* The binary file of a figure, data/NAME.fig: cars, people, and roadside things.
 * Written by tools/figures.py on the development machine, mapped by the game and used
 * where it lies. Little endian, half words at even addresses, words at multiples of four.
 *
 * A figure stands on z = 0 (for cars: ground midpoint between axles), looks along +x,
 * y is to its left, z up; lengths are units, 256 to the metre. There is no skeleton in
 * it: a pose is the place of every corner, and the game glides from pose to pose. */

#define FIG_MAGIC 0x47494644         /* "DFIG" */
#define FIG_VERSION 1

/* Header at byte zero of a figure file: table counts, byte offsets, skin size,
 * bounding dimensions, and OVERDRIVE 2 paint/lamp/part tables. */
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
  int paint_first;                   /* first palette index of body paint, or 0 if none */
  int paint_count;                   /* count of consecutive paint palette indices, or 0 */
  int nlamp;                         /* first nlamp tags are lamp spots (bit i of FigureDraw.lamps) */
  int default_parts;                 /* bitmask of optional part groups (1..30) shown by default */
  int at_lamps;                      /* offset of nlamp structs FigLamp, or 0 */
  int spare;                         /* reserved, 0 */
};

#define FIG_VERTS 900
#define FIG_TRIS 1200

/* A corner of a pose, packed: x in bits 0..9, y in 10..19, z in 20..31, in steps from
 * org. */

/* Its normal: a number of the table fig_normal (figure_normals.h, 162 directions). */

/* One triangle of a figure: vertex indices, draw flags, integer texel UVs, optional
 * visibility group, and optional lamp index. */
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
  unsigned char part;                /* 0: always shown; 1..30: shown when bit (part - 1) is set */
  unsigned char lamp;                /* 0: normal; 1..32: lens lit by bit (lamp - 1) of FigureDraw.lamps */
};
#define TRI_BOTH 1                   /* seen from both sides */
#define TRI_CLEAR 2                  /* texels of colour 0 are holes */
#define TRI_GLASS 4                  /* see-through glass: draw after opaque, blend, no depth write */
#define TRI_SHINY 8                  /* lacquered paint / chrome: receives FigureDraw.shine highlights */

/* When passed in a FigureDraw.parts bitmask, bit 31 replaces default_parts instead of
 * OR-ing on top of it (needed to hide a default-on part such as stationary wheel spokes). */
#define FIG_PARTS_EXPLICIT 0x80000000u

/* Glow parameters for one lamp tag (indices 0 .. nlamp - 1 in at_tags). */
struct FigLamp {
  short colour;                      /* 0x0BGR glow colour when burning */
  short size;                        /* glow radius in units (256 = 1 m) */
  unsigned char kind;                /* LAMP_* */
  unsigned char mirrors;             /* 1: casts a reflection streak on wet road */
  short spare;
};
#define LAMP_HEAD 0                  /* headlight */
#define LAMP_FOG 1                   /* fog or auxiliary front lamp */
#define LAMP_ROOF 2                  /* roof bar lamp */
#define LAMP_TAIL 3                  /* rear tail lamp */
#define LAMP_BRAKE 4                 /* rear brake lamp */
#define LAMP_BLINK 5                 /* amber turn/hazard indicator */
#define LAMP_REVERSE 6               /* white reversing lamp */
#define LAMP_BEACON 7                /* blue/amber rotating roof beacon */
#define LAMP_CABIN 8                 /* warm interior / rear-window lamp */

struct FigAnim {
  int name;                          /* offset */
  short frame;                       /* first pose */
  short count;
  short ticks;                       /* 60ths of a second from pose to pose */
  short flags;                       /* ANIM_* */
  short event[4];                    /* pose numbers within the movement at which something happens,
                                        or -1 */
};
#define ANIM_LOOP 1                  /* after the last pose comes the first */

/* Where a named spot of the figure is in a pose, and where it points (2.14). */
struct FigSpot {
  short x;
  short y;
  short z;
  short dx;
  short dy;
  short dz;
};

#endif
