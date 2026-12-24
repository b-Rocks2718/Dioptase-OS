#ifndef FIREDAMP_LOOK_H
#define FIREDAMP_LOOK_H
#include "cell.h"

/* How a stratum looks: its palette, the textures its cells and walls are
 * painted with, props to stamp into it, and the far view behind the holes in
 * the wall. Files data/N.look are made by tools/pack.py from painted pictures.
 *
 * Colours are kept as logarithms, because then light times surface is one
 * addition. A tone is three fields of ten bits, red on top, each a logarithm in
 * steps of a sixty-fourth of an octave (the lowest two bits are room for
 * interpolation). Fields never overflow into each other: tools/pack.py and
 * light.c keep surface + tint + relief + light within a field. */
#define TONE(r, g, b) ((unsigned)(r) << 20 | (unsigned)(g) << 10 | (unsigned)(b))
#define TONE_OPAQUE 0x80000000u      /* on a colour: the wall behind does not show through */
#define TONE_WET 0x40000000          /* on a colour: the wall behind wavers */
#define TONE_WHOLE 0x3FCFF3FC        /* a tone without its fraction bits */

/* Relief: a surface can lean towards the light or away from it. Every colour has
 * a lean of its own, and the palette is worked out for each of 5 x 5 directions
 * the light can come from. */
#define SLANTS 25

/* Textures repeat every 256 pixels. Which one is what: */
#define TEXTURE_W 256
#define TEX_ROCK 0
#define TEX_HARDROCK 1
#define TEX_DIRT 2
#define TEX_BRICK 3
#define TEX_WOOD 4
#define TEX_ORE 5                    /* coal and what else can be mined */
#define TEX_METAL 6
#define TEX_GROWTH 7                 /* moss, fungus, vines */
#define TEX_CLEAR 8                  /* ice, crystal, glass */
#define TEX_OTHER 9
#define TEX_WALL 10                  /* 10-15 are for the wall behind */
#define TEXTURES 16

#define VISTA_W 512                  /* repeats sideways */
#define VISTA_H 384

/* A byte per pixel, and the colours those stand for. */
struct Texture {
  unsigned short colour[256];
  unsigned char pixel[65536];        /* TEXTURE_W x TEXTURE_W */
};

/* A prop: cells and wall to be copied into a world while it is built. */
#define STAMP_LEAVE 0                /* a cell or wall pixel that changes nothing */
#define STAMP_HOLE 0xFFFF            /* a wall pixel that opens the wall to the far view */
#define STAMP_CLEAR 0xFFFF           /* a cell that becomes air */
struct Stamp {
  char name[16];
  short w;
  short h;
  int cells;                         /* offset in the file of w * h halfwords, or 0 */
  int wall;                          /* the same for the wall */
};

/* The head of a .look file: the colours of all cells, in light and in themselves, and
 * where its patterns, pieces and pictures are. */
struct Look {
  unsigned tone[COLOURS];
  unsigned gives[COLOURS];           /* world_gives: solidity and shine */
  signed char lean_x[1024];          /* -7 .. 7 */
  signed char lean_y[1024];
  unsigned vista_tone[256];          /* light included */
  unsigned short ambient[4];         /* red, green, blue light in the open, 1024 = full */
  unsigned char curve[768];          /* logarithm of light to brightness, 0..240: red, green, blue */
  int vista;                         /* offset in the file of VISTA_W x VISTA_H bytes, or 0 */
  int texture[TEXTURES];             /* offsets of struct Texture, or 0 */
  int stamps;                        /* how many */
  int stamp_list;                    /* offset of that many struct Stamp */
};

#define LOOK_TEXTURE(look, n) ((struct Texture*)((char*)(look) + (look)->texture[n]))
#define LOOK_STAMP(look, n) ((struct Stamp*)((char*)(look) + (look)->stamp_list) + (n))

/* The stamp of that name, or NULL; and its number, or -1. */
struct Stamp* look_stamp(struct Look* look, char* name);
int look_stamp_number(struct Look* look, char* name);

/* The colours of the wall where it ends at a hole, so that one sees how thick it
 * is: the edge as it faces up, down, left and right, and a dark line behind it.
 * They are made from the colours of the wall and of the far view, whose light
 * falls on them. To be called before the palettes are worked out. */
#define RIM_UP 0
#define RIM_DOWN 1
#define RIM_LEFT 2
#define RIM_RIGHT 3
#define RIM_BEHIND 4
void look_rims(struct Look* look);

#endif
