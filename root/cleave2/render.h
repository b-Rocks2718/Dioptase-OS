#ifndef CLEAVE_RENDER_H
#define CLEAVE_RENDER_H
#include "level.h"

/* The renderer, in two halves.
 *
 * scene.c runs in the main process. From the eye it walks through the openings
 * of the region, and through clefts, mirrors and windows into further views, and
 * writes down what can be seen as a tree of nodes: one node per box and way of
 * seeing it.
 *
 * raster.c and walk.s run in the workers, a row at a time. They walk the same
 * tree with the exact interval of the row that each node covers, so every pixel
 * of wall is drawn once, by whichever plane of its box is nearest, and no two
 * neighbouring pieces can ever leave a crack or overlap. Moving things are
 * polygons with a depth test, drawn when the walls of their view are done.
 *
 * All of it is linear functions of the screen: a pixel (x, y) looks along the
 * ray d0 + x*dx + y*dy, whose components are in world axes. A wall plane at
 * distance D along axis a is hit at depth z = D / ray[a], so 1/z is that
 * component times 1/D. A view through a cleft has the same screen and the same
 * rays with their axes exchanged. If its ends differ in size the eye behind it
 * stands that much further away or nearer, and all lengths there are in the
 * metres of the world behind; no two views ever compare their depths. */

#define SCR_W 320
#define SCR_H 236            /* rows of the pixel layer a program can map */
#define SCR_CX 160
#define SCR_CY 118
#define FOCAL 160            /* pixels; 90 degrees across the screen */

#define MAX_NODES 640
#define MAX_VIEWS 30
#define MAX_POLYS 1000
#define MAX_POLY_EDGES 12
#define MAX_NODE_EDGES 12

#define S_BITS 25            /* fraction bits of 1/z */

/* The structures from here to struct View are read by walk.s, which knows the
 * offsets of their members. */

/* One line on the screen: in row y, the first column whose centre is not left
 * of it is (x0 + slope * y) >> 12. */
struct ScreenEdge {
  int x0;                            /* Q12, rounding included */
  int slope;
};

/* A wall plane as the raster needs it. Axes are 0..2. */
struct Plane {
  int axis;                  /* ray component that measures depth against it */
  int inv;                   /* 1/D, Q27, signed */
  int ds;                    /* change of 1/z per pixel, Q25 */
  int u_axis;                        /* ray components that move along the texture */
  int v_axis;
  int far1;                          /* smaller texture levels start below these 1/z */
  int far2;
  int far3;
  int textured;              /* 11 + density of the texture, 0 where the whole side is open */
  int u0[4];                 /* per level: texel column of the eye's foot point, Q16 */
  int v0[4];                 /* and its row, as an address with 10 fraction bits */
};

#define NODE_PLAIN 0
#define NODE_GLASS 1         /* seen through a pane: tinted afterwards */
#define NODE_CLEFT 2         /* continues in another view */

/* A box as seen through one opening after another: the part of the picture
 * where it shows, and its walls. */
struct Node {
  struct Node* sibling;
  struct Node* child;
  int kind;
  int y0;                            /* rows it can reach */
  int y1;
  int nleft;                         /* left edges come first; at least one of each, */
  int nright;                        /* but for the first node of all, which has none */
  struct ScreenEdge edge[MAX_NODE_EDGES];
  int view;                  /* index of the view its planes belong to */
  int door_axis;                     /* plane of the cleft, in the outer view */
  int door_inv;
  int veil;                  /* a mirror: sixteenths of the light it keeps, and the wall it is in
                                is drawn on top; 0 for all others */
  int inv[6];                /* 1/D of the wall on each side, 0 for one that cannot be seen */
  struct Plane plane[6];             /* only those that can */
};

/* fill of a polygon */
#define FILL_FLAT 0          /* one colour */
#define FILL_TEX 1           /* textured like a wall */
#define FILL_GLOW 2          /* one colour added to what is behind; no depth */
#define FILL_TEXGLOW 3       /* a texture added to what is behind; no depth */
#define FILL_DARK 4          /* takes a quarter of the light away; no depth */

/* A flat convex piece of a moving thing, already clipped to what may show. */
struct Poly {
  int next;                          /* next in the same view, or -1 (models.c) */
  int y0;                    /* rows */
  int y1;
  int x0;                    /* columns it can reach, for limiting depth fills */
  int x1;
  int nleft;                         /* as in struct Node */
  int nright;
  struct ScreenEdge edge[MAX_POLY_EDGES];
  int fill;
  int color;
  int mip;
  int r0[3];                 /* rays in the piece's own frame: along its normal, */
  int rx[3];                 /* and along the texture's u and v; Q30 as in View */
  int ry[3];
  struct Plane plane;        /* with axes 0, 1, 2 meaning those three */
};

/* The rays of a camera, or of its image behind passages: pixel (x, y) looks
 * along d0 + x*dx + y*dy. */
struct View {
  int d0[3];                         /* Q30 */
  int dx[3];
  int dy[3];
};

/* Everything the workers need for one picture. */
#define MAX_SHADES 4
#define ROW_THINGS 257               /* polygons in a row, and the end of its list */
#define THING_VIEW 1024              /* step from one view's entries to the next one's; > MAX_POLYS */
#define THINGS_END 32767             /* > any entry */
#define REACH_ROWS 8
#define REACH_BANDS 30               /* of them, for SCR_H rows */
struct Frame {
  int nnodes;
  int nviews;
  int npolys;
  int tool;                          /* picture of tool.h on top of it all, or -1 */
  int number;                        /* what is written on its wearer's wrist */
  int split;                         /* the picture is cut in two that have drifted apart, each by
                                        so many pixels */
  int inset;                         /* the node that fills the window INSET_X.. of the picture, or 0; */
  int other;                         /* the number that is shown in its corner */
  int tool_x;                        /* column and row of its corner */
  int tool_y;
  int nshades;
  int shade[MAX_SHADES][5];          /* parts darkened for text: x0 y0 x1 y1, and how often
                                        their light is halved */
  struct View view[MAX_VIEWS];
  /* The polygons that reach row y are thing[0][y], thing[1][y] and so on, up to
   * THINGS_END: view * THING_VIEW + number, views in order and those of one
   * view in the order they are drawn. The lists are short, and lie side by side
   * so that those of neighbouring rows share their pages. */
  unsigned short thing[ROW_THINGS][SCR_H];
  /* First and end column that the polygons of a view reach in a band of rows:
   * walls outside of them need no depth. */
  int reach[REACH_BANDS][MAX_VIEWS][2];
  struct Node node[MAX_NODES];
  struct Poly poly[MAX_POLYS];
};

/* A window in the picture through which somebody else's eyes look: all that they
 * see, at a quarter of its size. */
#define INSET_X 8
#define INSET_Y 8
#define INSET_W 80
#define INSET_H 59

/* A camera or its image behind a cleft. In an inset the first two rows are not
 * unit vectors: they are such that a point is in column SCR_CX + FOCAL * right /
 * forward of the whole picture there, too. */
struct Eye {
  int pos[3];                /* Q16 */
  int m[3][3];               /* Q30, rows: right, down, forward */
};

/* A motion of the world by quarter turns that may also enlarge it, or for a
 * mirror turn it over: out[i] = sign[i] * (in[axis[i]] - from[i]) * 2^shift + to[i]. */
struct Warp {
  int axis[3];
  int sign[3];
  int from[3];
  int to[3];
  int shift;
};

void warp_point(struct Warp* w, int* in, int* out);

/* A direction keeps its length, a speed or a distance grows with the world. */
void warp_vector(struct Warp* w, int* in, int* out);
void warp_scaled(struct Warp* w, int* in, int* out);

/* A length after `shift` doublings; negative ones halve it. */
int sized(int length, int shift);

/* An opening for sight that leads to another view: part of the outline of a
 * cleft, in one box, or a mirror or a window to the sky. clefts.c keeps them;
 * those of a box are a chain that begins at its `links`. */
#define LINK_VERTS 12
struct SightLink {
  struct SightLink* next;
  struct LevelBox* box;              /* the wall it is in */
  int dir;
  struct LevelBox* to;       /* box behind it */
  int via;                   /* number of the end (of the second way out, for that half of a fork), or VIA_* */
  struct Warp* warp;
  int veil;                          /* as in struct Node */
  int nvert;
  int vert[LINK_VERTS][3];   /* Q16 */
  int lo[3];                 /* their extremes */
  int hi[3];
};
#define VIA_MIRROR 64                /* and more: the mirrors of a slot */
#define VIA_SKY 255

/* scene.c: build the display list for a camera. One that is inside a wall sees
 * what it would see from the nearest place in a room. The angles are those of
 * somebody for whom direction `up` is up: yaw turns from the first of its two
 * level axes (up_axes) towards the second, pitch looks up, roll tilts the picture
 * clockwise. */
void scene_eye(struct Eye* e, int* pos, int up, int yaw, int pitch, int roll);
void scene_build(struct Frame* f, struct Eye* e);

/* Add what a second camera sees to a display list that is built, in the window
 * INSET_X.. of the picture. */
void scene_inset(struct Frame* f, struct Eye* e);

/* The two level axes 0..2 for each way up: first x second is up. */
extern int up_axes[6][2];

/* A vector given along those two axes and up, in world axes, and back. */
void from_frame(int up, int* in, int* out);
void to_frame(int up, int* in, int* out);

/* What scene_build found, for drawing moving things: eye and boxes of a view. */
struct SeenView {
  struct Eye eye;
  int parent;                        /* view and link it was reached through, -1 */
  int via;
  int slot;                          /* where its boxes are */
  int flipped;                       /* seen in an odd number of mirrors */
  int door;                          /* everything in it lies in front of this plane: its normal, */
  int door_at;                       /* 0..5, and its place along that axis; -1 for view 0 */
  int small;                         /* it is in the inset */
  int box_bits[16];
  int x0;                    /* columns and rows it shows up in */
  int x1;
  int y0;
  int y1;
};
extern struct SeenView seen_views[MAX_VIEWS];

/* raster.c: draw rows y0..y1 of a frame into a picture of SCR_W columns. */
void raster_rows(struct Frame* f, unsigned short* picture, int y0, int y1);

#endif
