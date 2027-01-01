#ifndef GEO_BODY_H
#define GEO_BODY_H
#include "frame.h"

/* Bodies: pieces of the world that have come loose and move, ships, the whale. Each is a
 * small world of its own, a box of blocks, with a place and a heading; the player walks,
 * digs and builds on it as on the ground. They lie in shared memory, for the workers
 * draw them (model.c). */

#define BODIES_MAX 6
#define BODY_W 48                    /* the most blocks along x and z, and up */
#define BODY_D 48
#define BODY_H 24
#define BODY_CELLS 55296
struct Body {
  int used;
  int kind;                          /* BODY_* */
  int w;                             /* blocks along x, z and y */
  int d;
  int h;
  int x;                             /* where the middle of the box's floor is, 16.16 */
  int y;
  int z;
  int yaw;                           /* 65536 to the turn; 0: its axes are the world's */
  int vx;                            /* what it moves by in a tick */
  int vy;
  int vz;
  int turn;
  int blocks;                        /* all of them; of these floats; and ballast */
  int floats;
  int ballast;
  int fan_x;                         /* what its fans push it by */
  int fan_z;
  int fans;                          /* fans with at least one free horizontal outlet */
  int star_x;                        /* first star in the box, or -1 if none */
  int star_y;
  int star_z;
  int helm;                          /* 1: it has one, at this block */
  int helm_x;
  int helm_y;
  int helm_z;
  int go_x;                          /* where the one at the helm wants to go in this tick */
  int go_y;
  int go_z;
  int from;                          /* number + 1 of the mark it was made from, or 0 */
  int a;                             /* what a kind makes of it */
  int b;
  int deck;                          /* where the player's feet were last, over its floor, 16.16; 0: nowhere */
  /* [(z * BODY_W + x) * BODY_H + y] */
  unsigned char vox[BODY_CELLS];
  /* The runs of blocks of each column: up to four pairs (bottom, top), 0 where none. */
  unsigned char runs[18432];
};
#define BODY_LOOSE 0
#define BODY_WHALE 1
#define BODY_SHIP 2
#define BODY_HOME 5                    /* on its way to where it belongs: the world moves it (3 and 4 are its own) */
extern struct Body* bodies;
#define BODY_AT(b, x, y, z) (b)->vox[((z) * BODY_W + (x)) * BODY_H + (y)]

/* 0, or -1. */
int body_init(void);
void body_clear(void);
/* Take whatever is in a box out of the world: the number of the new body, or -1. */
int body_take(int x0, int y0, int z0, int w, int h, int d, int kind);
/* A new one that nobody has cut out of anything: its box is empty, and it is not there yet; when
 * its blocks have been put in (BODY_AT), body_ready brings it to a place (16.16: the middle of
 * its floor), or says 0 if something is in the way there. */
int body_new(int w, int h, int d);
int body_ready(int which, int x, int y, int z);
/* What its floats carry more than it weighs, in blocks; less than 0: it sinks. */
int body_lift(int which);
/* After a world has been loaded: take the bodies its marks speak of out of it. */
void body_from_marks(void);
/* The block at (x, y, z) has gone or come: does something come loose? */
void body_check(int x, int y, int z);
/* Somebody touches a helm that is still part of the world: show what holds it there. */
void body_ask(int x, int y, int z);
void body_tick(void);
/* The window of the endless world moves (game.h). A ship that would be left outside waits there as it
 * is (body_leave), and is back when all the land around it is. What has been built around a helm and
 * is held by nothing comes loose when its tile comes up. */
void body_leave(int which);
int body_goods(int item, int waiting);
void body_return(void);              /* all that wait where the window is now */
void body_before_shift(int dx, int dz);
void body_shift(int dx, int dz);
void body_tile_in(int slot, int x0, int z0);
void body_draw(struct Frame* f);

/* Does anything of a body stop a box of that size at a place? Its number + 1, or 0. */
int body_stops(int x, int y, int z, int half, int height);
/* The same for anything of a body that one can climb. */
int body_climbed(int x, int y, int z, int half, int height);
/* And for what its railings are made of. */
int body_railed(int x, int y, int z, int half, int height);
/* The body a box at a place stands on: its number, or -1. */
int body_under(int x, int y, int z, int half);
/* Is a place in the air of a body: in the box of it, or not farther out than that? */
int body_air(int which, int x, int y, int z, int out);
/* Carry a point along with a body for this tick. */
void body_carry(int which, int* x, int* y, int* z, int* yaw);
/* Follow a ray: the nearest block of a body within `far` (16.16): its number, or -1; the
 * block and its side (in the body's own axes) and the distance are in body_ray_*. */
int body_ray(int x, int y, int z, int dx, int dy, int dz, int far);
extern int body_ray_x;
extern int body_ray_y;
extern int body_ray_z;
extern int body_ray_face;
extern int body_ray_dist;
/* Make a block of a body another one. A place outside the box is added to it if there is
 * room: 0 if not. */
int body_put(int which, int x, int y, int z, int type, int face);
/* Somebody at the helm of a body wants to go this way in this tick (16.16 blocks). */
void body_steer(int which, int x, int y, int z);
/* Move a body at once, if nothing of the world is in its way there: 1 if it went. */
int body_shove(int which, int dx, int dy, int dz);
/* The body whose helm is within reach of a place: its number, or -1. */
int body_helm_near(int x, int y, int z);
/* Put the blocks of a body back into the world where they are, to the nearest whole
 * place, and be done with it. */
void body_land(int which);
/* For the file: all bodies as words, their number returned; and back, after
 * body_from_marks. There is room for six boxes of the full size, 13837 words each, and for a
 * note of 13 words for each of the marks whose body is gone. */
#define BODY_SAVE_WORDS 84000
int body_save(unsigned* out, int most);
void body_load(unsigned* in, int words);
/* From a body's own axes into the world. */
void body_out(struct Body* b, int lx, int ly, int lz, int* x, int* y, int* z);

#endif
