#ifndef CLEAVE_RASTER_H
#define CLEAVE_RASTER_H
#include "render.h"

/* The inner loops. walk.s and span.s have them in assembly for Dioptase, and
 * tools/host/walk_ref.c and span_ref.c in C for the development machine. */

/* The row that is being drawn: what of, and where to. The offsets are known to
 * walk.s. */
struct Row {
  unsigned short* out;               /* its first pixel */
  int* depth;                /* 1/z of each column, Q25; one more to spare */
  unsigned short* glow;              /* room for a row of texels about to be added to it */
  int y;
  struct View* view;
  struct Poly* poly;
  unsigned short* thing;             /* its list of polygons: Frame.thing[0][y] */
  int* reach;                        /* [view][2], of its band: see Frame */
  int ray[3][2];             /* for each axis the ray of the first node's view in */
                             /* column 0, and its change from column to column */
  char* tex_lo;              /* textures are read between these two */
  char* tex_hi;
};

/* Draw columns x0..x1 of the row, x0 < x1: what the first node shows, with all
 * that is behind its openings, and the polygons of its view in front of it. */
void walk_row(struct Row* row, struct Node* first, int x0, int x1);

/* n pixels of one colour; n pixels with a colour, or a row of colours, added,
 * each channel stopping at full. */
void span_fill(unsigned short* dst, int n, int color);
void span_add(unsigned short* dst, int n, int color);
void span_add_row(unsigned short* dst, int n, unsigned short* src);

/* n pixels at three quarters of their brightness. */
void span_dark(unsigned short* dst, int n);

/* n pixels at half their brightness. dst is at a word, n is even. */
void span_dim(unsigned short* dst, int n);

/* n pixels as a mirror shows them that gives back k sixteenths of the light. */
void span_veil(unsigned short* dst, int n, int k);

/* n pixels as seen through glass: a little paler, and much paler in streaks
 * that come back every 64 pixels. phase is where in that pattern the first
 * pixel is. */
void span_glaze(unsigned short* dst, int n, int phase);

/* Copy n pixels. */
void span_copy(unsigned short* dst, unsigned short* src, int n);

/* Copy blocks of 32 pixels: ten to a row. */
void copy_rows(void* to, void* from, int blocks);

/* Append an entry to the polygon lists of n > 0 rows (see Frame.thing), given
 * where each of them goes on; leaves out those that have come to row `full`. */
void list_add(unsigned short** at, int n, int entry, unsigned short* full);

#endif
