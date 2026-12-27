#ifndef CLIP_H
#define CLIP_H

/* Running into things. Whatever moves is an upright cylinder; what stands in its way are the
 * convex solids of the region, the pieces that move, and loose bodies (body.h). */

/* What a sweep minds. */
#define CLIP_BODY 0                  /* everything */
#define CLIP_SHOT 1                  /* not bars, nor rails that nobody sees */
#define CLIP_SIGHT 2                 /* nor glass */
#define CLIP_WORLD 4                 /* or-ed to one of them: loose bodies are left out */

struct Sweep {
  int x;                             /* where it ended, 16.16 m */
  int y;
  int z;
  int part;                          /* how much of the way that is, 0..65536 */
  int hit;                           /* HIT_* */
  int what;                          /* number of the piece or the loose body */
  int n[3];                          /* of what was hit, pointing out of it, 2.14 */
};
#define HIT_NOTHING 0
#define HIT_WORLD 1
#define HIT_PIECE 2
#define HIT_LOOSE 3

/* Move a cylinder in a straight line until something is in the way: from, to in 16.16 m, at
 * most 12 m; radius, and how far it reaches below and above the point, in units. What it is
 * inside of at the beginning is not in the way. */
void clip_sweep(struct Sweep* s, int* from, int* to, int radius, int low, int high, int mind);
/* The same for a point and any length. */
void clip_ray(struct Sweep* s, int* from, int* to, int mind);
/* Whether one can see from one place to another. */
int clip_sees(int* from, int* to);
/* Whether there is room for a cylinder whose foot is there. */
int clip_free(int x, int y, int z, int radius, int height, int mind);
#define CLIP_NONE -0x7FFFFFFF
/* The floor under a point, at most `most` units down: its height in 16.16 m, or CLIP_NONE. */
int clip_floor(int x, int y, int z, int most);

/* After a region has been loaded. */
int clip_init(void);
void clip_region(void);

/* Somebody who walks, falls and slides along walls. */
struct Mover {
  int x;                             /* the foot, 16.16 m */
  int y;
  int z;
  int vx;                            /* 16.16 m a tick */
  int vy;
  int vz;
  short radius;                      /* units */
  short height;
  short step;                        /* what it climbs in passing */
  short mind;                        /* CLIP_*: 0 everything */
  short ground;                      /* 1: stands on something */
  short on;                          /* HIT_* of that */
  short on_what;
  short wall;                        /* 1: ran into something upright in the last tick */
  short wall_what;                   /* HIT_* | number << 2 */
  int wall_n[3];
  int floor_n[3];
  int stepped;                       /* how much it was lifted or sank by a step, 16.16 m */
  int over;                          /* 1: the ceiling is its floor. The body hangs down from its foot; vz, the
                                      * normals and stepped count along its own up, z is the world's */
};
/* One tick on its way. Does not add gravity. */
void mover_tick(struct Mover* m);
/* clip_sweep in which heights, before and after, count along its own up: minus the world's for
 * somebody who is turned over. */
void mover_sweep(struct Mover* m, struct Sweep* s, int* from, int* to, int radius, int low, int high, int mind);

#endif
