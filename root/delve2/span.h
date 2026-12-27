#ifndef SPAN_H
#define SPAN_H

/* Filling rows of pixels: what is done some ten thousand times a picture.
 *
 * A face is a picture on a plane, seen by the eye. For the ray through pixel (x, y) three
 * numbers are straight functions of x and y: a, how steeply it meets the plane; b and c,
 * how it goes along the two axes of the picture. The place in the picture is
 * dist / a * (b, c) from the point under the eye. That is worked out every 16 pixels, and
 * the light from the net of the face with it; in between both go in straight lines.
 *
 * Light and texel meet in one word: three fields of ten bits, red in bits 1..10, green
 * in 11..20, blue in 21..30. The upper five bits of a field are the step of light, the
 * lower five the colour of the texel; whoever has a least light of its own sets the
 * upper bits, too. Each field goes through a table that gives four bits of the pixel. */

/* Only the single-process guest selftest selects the C path at run time. */
extern int draw_reference;

#define SPAN 16
#define UV_FRAC 10                   /* bits after the point of texel coordinates */
#define LIGHT_BITS 0x7C1F07C0        /* the upper five bits of the three fields */
#define LIGHT_LEAST 5                /* a net of light stays between these in each of its fields */
#define LIGHT_MOST 490

/* A face as the rows of pixels need it. The first eight are for the row being drawn, at
 * x = 0, with the step to the next pixel. (The order is known to span.s.) */
struct Paint {
  int a;
  int b;
  int c;
  int deep;                          /* nearness, 16.16 */
  int ax;
  int bx;
  int cx;
  int deepx;
  int dist;                          /* 15 bits of the distance of the plane from the eye */
  int shift;                         /* and where its point is, see span_place */
  int u;                             /* the point under the eye */
  int v;
  unsigned* net;                     /* light: net_w points in a row */
  int net_w;
  int net_h;
  int net_u;                         /* place of its first point, */
  int net_v;
  int net_shift;                     /* and bits of the way to the next one */
  unsigned* palette;
  unsigned char* level[4];
  int log2;                          /* of the size of level[0] */
  int near0;                         /* nearness (16 bits) from which each copy is used */
  int near1;
  int near2;
  /* From one row to the next. */
  int ay;
  int by;
  int cy;
  int deepy;
};

/* The table: for step of light and colour i (10 bits), dither place k (0..3) and channel j
 * the pixel's bits are at g_shade[i * 16 + k * 3 + j]. All that one step of light needs
 * lies within 1 KiB. */
extern unsigned short* g_shade;
#define SHADE_WORDS 8192             /* its size */
/* What is added to light at the four dither places, and which of the places each of four
 * pixels has, by the last two bits of the row. */
extern unsigned g_grain[4];
extern unsigned char g_order[4][4];
extern unsigned g_beside[10];

/* Draw pixels x0 .. x1 - 1 of row y of a face, colour and nearness. */
void span_run(struct Paint* p, int y, int x0, int x1);
/* The same with holes where the texel is 0. */
void span_run_holes(struct Paint* p, int y, int x0, int x1);
/* FACE_ADD and FACE_WATER change colour only. FACE_CLEAR can mask either. */
void span_blend(struct Paint* p, int y, int x0, int x1, int flags);
/* Pixels of x0 .. x1 - 1 at or behind the face, as runs: writes pairs to
 * out, at most `most` of them, and returns how many. */
int span_nearer(struct Paint* p, int y, int x0, int x1, short* out, int most);
/* The place in the picture and the light at pixel x of the row. */
void span_place(struct Paint* p, int x, int* u, int* v);
unsigned span_light(struct Paint* p, int u, int v);

#endif
