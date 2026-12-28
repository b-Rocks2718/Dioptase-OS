#ifndef SPAN_H
#define SPAN_H
/* Figures are projected once. The parent writes the triangle list before
 * the terrain barrier and all hands consume it as read-only, in disjoint rows. */
#include "frame.h"
#include "figures.h"
#include "figure_format.h"

#define Z_CLIP 128                   /* half a metre, in 1/256 m */
#define LIGHT_BITS 0x7c1f07c0u       /* five light bits above each five-bit ink */

/* The same corner in camera units (positive y down) and sixteenths of
 * a pixel. A clipped corner has q = 0 until the cut is made. */
struct Vertex {
  int x; int y; int z;
  int sx; int sy; int q;
  int outside;
  struct Tint plain;
  struct Tint metal;
};

/* What the hands need of a projected corner, four words: place in
 * sixteenths of a pixel, reciprocal depth, and its two lights as three
 * fields of ten bits (LIGHT_AT). A corner that is too far off the
 * screen for a short is only ever used through its clipped edges.
 * facet.s knows the offsets. */
struct Corner {
  short x; short y;
  int q;
  unsigned plain;
  unsigned metal;
};
#define LIGHT_AT(r,g,b) ((unsigned)(r) | (unsigned)(g) << 10 | (unsigned)(b) << 20)
/* Interpolation may leave the range by a few units before the tables
 * read five bits of a light, so the lights themselves keep away from
 * both of its ends. */
#define LIGHT_LEAST 8
#define LIGHT_MOST 487

/* One triangle of a figure, made once from the file: corners as byte
 * offsets into the figure's row of struct Corner, texels as pairs and
 * the larger side of the texel box, which chooses the mip. */
struct Face {
  short a; short b; short c;
  unsigned char flags;               /* TRI_* and SEE_THROUGH for glass */
  unsigned char part;
  unsigned short ua; unsigned short ub; unsigned short uc;
  unsigned char extent;
  unsigned char lamp;
};

/* A corner in the eye's space, in units, with its outcode: OUT_NEAR, four
 * bits for the sides of a pyramid as wide as it is deep, which holds the
 * picture, and OUT_CUT for one too far out to be projected. */
struct View { int x; int y; int z; int out; };
#define OUT_NEAR 1
#define OUT_SIDES 31
#define OUT_CUT 32

/* All faces of one figure on their way into the triangle list. */
struct Facets {
  struct Face* face;
  int count;
  struct Corner* corner;
  unsigned parts;                    /* shown optional parts, bit 0 is part 1 */
  unsigned lamps;                    /* lit lenses likewise */
  int look;                          /* flags for every face */
  int owner;
  int levels;                        /* coarsest mip of the skin */
  struct View* view;                 /* the corners in the eye's space, if any face may need cutting */
  unsigned short* cuts;              /* and the numbers of those that do */
  int cut;
};

/* Everything that turns the packed corners of a pose into the eye's
 * space, in units with eight more bits. */
struct Place {
  int m[9];
  int at[3];
  int post;                          /* taken off the rotated sums */
  int focal;                         /* sixteenths of a pixel */
  int mix;                           /* 0..256 from pose a to b */
  unsigned* a;
  unsigned* b;
  unsigned char* normals;
  struct View* view;                 /* NULL: nothing of the figure is near the eye */
};

/* The mapped skin is immutable. Only a repainted palette lives in shared
 * scratch, and it is referenced by index, never by a private pointer. */
struct Skin {
  unsigned* palette;
  unsigned char* level[4];
  int log2;
};
extern struct Skin skins[FIG_COUNT];

/* Bank selectors change private pointers only, never shared contents.
 * The parent creates both banks before forking the workers. */
void figure_bank(int slot);
void shadow_bank(int slot);
void span_bank(int slot);
void glow_bank(int slot);
void blast_bank(int slot);
void overlay_bank(int slot);

/* Parent-only projection, also used for particles. */
void eye_point(struct Camera* c, struct Vertex* p, int x, int y, int z);
void project_point(struct Camera* c, struct Vertex* p);
void figures_prepare(struct Frame* f);
void figures_draw(struct Frame* f, int first, int last);
int span_init(void);
void span_begin(void);
int span_room(int faces);
/* The next corners of the shared pool, NULL when it has no room. */
struct Corner* span_corners(int n);
/* Lights of the 162 file normals for the figure in hand, made by the
 * parent before its corners. */
struct Tone { unsigned plain; unsigned metal; unsigned serial; unsigned spare; };
#define TONES 162                    /* as many as FIG_NORMAL_COUNT */
extern struct Tone tones[TONES];
/* Project the listed corners: the number in the pose below, the byte
 * offset in `out` above bit 16. Then take in the faces. `reach` says how
 * the figure stands: SPAN_WHOLE if no part of it comes near the eye or
 * far off the screen, SPAN_NEAR if some may, SPAN_HUGE if its corners are
 * so far away that the assembly's products would not fit. */
#define SPAN_WHOLE 0
#define SPAN_NEAR 1
#define SPAN_HUGE 2
void span_project(struct Place* p, unsigned* list, int count, struct Corner* out, int reach);
void span_facets(struct Camera* cam, struct Facets* f, int reach);
int mix_ink(int a, int b, int k);
int glow_init(void);
int overlay_init(void);
void overlay_prepare(struct Frame* f);
void overlay_draw(struct Frame* f, int first, int last);
void glow_prepare(struct Frame* f);
void glow_draw(int first, int last);
int light_add(unsigned pixel, unsigned colour);
/* Dynamic strips use DRAWN_FIGURES as the extra material slot. Submit
 * on the parent after figures_prepare with zero UVs, TRI_BOTH, and
 * vertex.plain channels 0..256. Check span_room before each batch. */
void span_face(struct Camera* cam, struct Vertex* v, struct FigTri* t, int flags, int owner);
void span_draw(struct Frame* f, int first, int last, int pass);
#define LIT_LENS 16
#define SEE_THROUGH 32
#define IN_FRONT 64
/* Per-instance skin changes and aerial perspective, shared across bands.
 * The palette is the skin's, repainted, one bit further left. */
struct Finish {
  int fig;
  unsigned palette[256];
  int mist;
  int air;
  int opacity;
  unsigned filter;                   /* mist contribution and source weight for brush */
};
extern struct Finish* finishes;
#endif
