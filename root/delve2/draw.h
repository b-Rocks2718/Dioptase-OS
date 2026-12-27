#ifndef DRAW_H
#define DRAW_H
#include "region.h"

/* The renderer: polygons in any position, each pixel lit in three colours. draw.c walks
 * through the zones from front to back and finds out what is seen, span.c (and span.s, the
 * same in assembly) fills rows of pixels, figure.c draws triangles, glow.c what shines.
 *
 * Several processes draw one picture, each a band of rows (crew.h). All of them walk
 * through the world by themselves; what they write are only their own rows. */

#define VIEW_W 320
#define VIEW_H 236                   /* what a user program can reach of the 240 rows there are */
#define FOCAL 190                    /* pixels: 80 degrees from side to side */

struct Camera {
  int x;                             /* 16.16 m */
  int y;
  int z;
  int yaw;                           /* 65536 to the turn, 0 east, a quarter: north */
  int pitch;                         /* up positive, within a quarter */
  int roll;                          /* the head leans to the right */
  int focal;                         /* FOCAL, or more to look closer */
  int zone;
};

#define GLIMS_MAX 24
/* A light that moves. It has no shadow, but does not get through walls into zones that
 * are not joined with its own by an opening within its reach. */
struct Glim {
  int x;
  int y;
  int z;
  int radius;                        /* 16.16 m; at most 15 m */
  short r;                           /* at its middle, 256 is "as painted" */
  short g;
  short b;
  short zone;
};

/* Where the pieces of the region are, for those that are not at home. */
#define PIECE_AT_HOME 0
#define PIECE_AWAY 1                 /* not drawn */
#define PIECE_SHIFTED 2              /* moved by x, y, z units */
#define PIECE_TURNED 3               /* and turned by yaw about its org, 65536 to the turn */
#define PIECE_TIPPED 4               /* turned about the level axis along yaw, by tip */
struct PieceAt {
  short how;
  short x;
  short y;
  short z;
  int yaw;
  int tip;
};
#define PIECES_MAX 512

/* What the pictures of the world need besides the camera: filled in by the game while the
 * picture before is drawn. */
struct Scene {
  struct Camera cam;
  int nglim;
  struct Glim glim[GLIMS_MAX];
  unsigned char style[STYLE_MAX];    /* of each layer of light, 0 .. 16 */
  unsigned char shut[256];           /* by door number: 1 closes its openings */
  struct PieceAt piece[PIECES_MAX];
  int time;                          /* ticks, for what flows */
  int fog;                           /* light lost with each metre, in 1/16 of 1/512 */
  int sky;                           /* light of the painted sky, 512 as painted; 0: the same */
};

/* The buffers of the picture being drawn. */
extern unsigned short* g_pic;        /* VIEW_W * VIEW_H pixels, 0x0BGR */
extern unsigned short* g_deep;       /* nearness of each pixel, DEEP_AT_1M at a metre, 0 far away */
#define DEEP_AT_1M 6553

/* The eye in the frame of what is being drawn: a piece that has moved is drawn by moving
 * the eye instead. */
struct Eye {
  int ux;                            /* units */
  int uy;
  int uz;
  int fx;                            /* and 1/16 of units */
  int fy;
  int fz;
  int rt[3];                         /* right, up, forward: 2.14 */
  int up[3];
  int fw[3];
};
extern struct Eye g_eye;             /* in the frame of the region */

/* Prepare tables: how light and colour make a pixel. dark is the colour that everything
 * goes over into without light, 0..255 each. */
void draw_tables(int dark_r, int dark_g, int dark_b);
/* Reserve this process's memory. 0, or -1. */
int draw_init(void);
/* Set up the eye and the band of rows for a scene. */
void draw_begin(struct Scene* s, int row0, int row1);
/* The zones and their pieces. */
void draw_world(void);
/* What water, webs and rays of light add, after everything solid is there. */
void draw_clear(void);
/* Whether anything of a ball (units) can be seen: in the band, before the eye, in a zone that
 * was drawn. */
int draw_sees(int x, int y, int z, int reach, int zone);
/* Whether a zone has been drawn in this picture. */
int draw_zone_seen(int zone);
/* The light that falls on something at a place (16.16 m) in a zone, packed as a luxel, from
 * the floor under it and the moving lights. */
unsigned draw_light_at(int x, int y, int z, int zone);

/* How much was drawn, for tuning. */
struct DrawCount {
  int zones;
  int nodes;
  int faces;                         /* looked at */
  int shown;                         /* with at least one pixel */
  int rows;
  int runs;
  int luxels;
  int pieces;
  int holes;                         /* pixels no zone has drawn */
};
extern struct DrawCount g_count;

#endif
