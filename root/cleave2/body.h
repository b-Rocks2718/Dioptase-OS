#ifndef CLEAVE_BODY_H
#define CLEAVE_BODY_H

/* What a body rests on: the number of a thing, or one of these. */
#define ON_WALL -1                   /* the region itself */
#define ON_NOTHING -2
#define ON_BUS -3                    /* minus the direction 0..5 it runs in */
#define ON_YOU 128                   /* plus the number of the other player; > any thing */

/* Bodies: boxes with sides along the axes that move, bump into things, and pass
 * through clefts. Each has a way that is up, one of the six directions, and a
 * size, an exponent of two. Lengths are what they are in the world: size only
 * says how they grow and which ends let the body pass. */
struct Body {
  int* pos;                          /* middle of the feet, or of a box */
  int* vel;                          /* Q16 metres per tick */
  int up;
  int size;
  int half;                          /* extent to every side, */
  int low;                           /* and below and above pos */
  int tall;
  int ref;                           /* height above pos of the point that must
                                        cross a cleft for the body to go through */
  int who;                           /* own thing index, or ON_YOU + player */
  int* mouth;                        /* what body_move remembers for body_unstick, 2 words: 1 + the
                                        direction into the wall of the end whose hole the body is
                                        in, or 0; and where that end's plane is */
  int skip;                          /* thing to pass through, or -1 */
  int climb;                         /* step up onto things this high */
  int hit;                           /* out: bit d set if stopped in direction d */
  int under;                         /* out: what it rests on */
  int passed;                        /* out: 1 + the end it went into, or 0; up, size and the
                                        lengths are then those behind it. Which way is up there
                                        by the building's own will (world_plumb) comes on top */
};

/* Move by one tick of velocity. */
void body_move(struct Body* b);

/* Remember the hole a body is in, after it was moved by other means. */
void body_note(struct Body* b);

/* The space a body takes up. */
void body_extent(struct Body* b, int* lo, int* hi);

/* Whether a box of space is free of walls, solid things and buses, for a body
 * of a size. */
int body_free(int* lo, int* hi, int who, int skip, int size);

/* Whether it is inside a wall or a solid thing. A bus does not count: it may
 * come up where somebody is, and they can walk out of it. */
int body_stuck(int* lo, int* hi, int who, int skip, int size);

#define ALL_THINGS -2                /* as `skip`: only walls count */
#define STEP_UP 22938                /* climbed without jumping: 0.35 m */

/* If a body is inside something, move it to the nearest place in the same room
 * where it is not: out of the hole it was in, if that has closed, or else up to
 * a metre along one axis, or past the thing it is in if that is larger. If
 * things leave no such place and it is inside a wall, get it out of that at
 * least. If it is only in a bus, put it on top if that is no higher than a
 * step. */
void body_unstick(struct Body* b);

/* Whether a point is in a room, and not in a wall, in glass or between bars. */
int body_in_room(int* p);

/* Extent of the solid parts of a thing, at most two. Returns how many. */
int thing_solids(int index, int lo[][3], int hi[][3]);

/* The axis 0..2 along which the two leaves of door `index` draw apart: the wide
 * one, but not that of its height unless it lies flat. */
int door_axis(int index);

/* Carry an extent through an end; the result is sorted again. */
void warp_extent(int which, int* lo, int* hi, int* out_lo, int* out_hi);

/* Move point p by d along direction dir. */
void step_along(int* p, int dir, int d);

#endif
