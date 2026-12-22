#ifndef CLEAVE_RENDER_H
#define CLEAVE_RENDER_H

/* The renderer, in two halves.
 *
 * scene.c runs in the main process. From the eye it walks through the openings
 * of the chamber, and through clefts into further views, and writes down what
 * can be seen as a tree of nodes: one node per box and way of seeing it.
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
 * rays with their axes exchanged. */

#define SCR_W 320
#define SCR_H 236            /* rows of the pixel layer a program can map */
#define SCR_CX 160
#define SCR_CY 118
#define FOCAL 160            /* pixels; 90 degrees across the screen */

#define MAX_NODES 220
#define MAX_VIEWS 24
#define MAX_POLYS 900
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
  int textured;              /* 0 where the whole side is open */
  int u0[4];                 /* per level: texel column of the eye's foot point, Q16 */
  int v0[4];                 /* and its row, as an address with 10 fraction bits */
};

#define NODE_PLAIN 0
#define NODE_GLASS 1         /* seen through a pane: tinted afterwards */
#define NODE_CLEFT 2         /* continues in another view */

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
  int inv[6];                /* 1/D of the wall on each side, 0 for one that cannot be seen */
  struct Plane plane[6];             /* only those that can */
};

/* A flat convex piece of a moving thing, already clipped to what may show. */
#define FILL_FLAT 0          /* one colour */
#define FILL_TEX 1           /* textured like a wall */
#define FILL_GLOW 2          /* one colour added to what is behind; no depth */
#define FILL_TEXGLOW 3       /* a texture added to what is behind; no depth */
#define FILL_DARK 4          /* takes a quarter of the light away; no depth */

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

/* A camera or its image behind a cleft. */
struct Eye {
  int pos[3];                /* Q16 */
  int m[3][3];               /* Q30, rows: right, down, forward */
};

/* A quarter-turn motion of the world: out[i] = sign[i] * in[axis[i]] + off[i]. */
struct Warp {
  int axis[3];
  int sign[3];
  int off[3];
};

void warp_point(struct Warp* w, int* in, int* out);
void warp_vector(struct Warp* w, int* in, int* out);

/* A cleft as an opening for sight: part of its outline, in one box, that leads
 * to another. clefts.c keeps the list. */
#define LINK_VERTS 12
struct SightLink {
  int box;                           /* the wall it is in */
  int dir;
  int to;                    /* box behind it */
  int which;                 /* cleft 0 or 1 */
  int nvert;
  int vert[LINK_VERTS][3];   /* Q16 */
  int lo[3];                 /* their extremes */
  int hi[3];
};
#define MAX_LINKS 16
extern struct SightLink sight_links[MAX_LINKS];
extern int sight_nlinks;
extern struct Warp cleft_warp[2];

/* scene.c: build the display list for a camera. One that is inside a wall sees
 * what it would see from the nearest place in a room. */
void scene_eye(struct Eye* e, int x, int y, int z, int yaw, int pitch, int roll);
void scene_build(struct Frame* f, struct Eye* e);

/* What scene_build found, for drawing moving things: eye and boxes of a view. */
struct SeenView {
  struct Eye eye;
  int parent;                        /* view and cleft it was reached through, -1 */
  int via;
  int box_bits[8];
  int x0;                    /* columns and rows it shows up in */
  int x1;
  int y0;
  int y1;
};
extern struct SeenView seen_views[MAX_VIEWS];

/* raster.c: draw rows y0..y1 of a frame into a picture of SCR_W columns. */
void raster_rows(struct Frame* f, unsigned short* picture, int y0, int y1);

#endif
