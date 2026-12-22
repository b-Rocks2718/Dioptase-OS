#ifndef CLEAVE_BODY_H
#define CLEAVE_BODY_H

#define GROUND_BUS -3

/* Bodies: upright boxes that move, bump into things, and pass through clefts. */
struct Body {
  int* pos;
  int* vel;                          /* Q16 metres per tick */
  int below[3];                      /* extent on the low and high side of pos */
  int above[3];
  int ref;                           /* height above pos of the point that must
                                        cross a cleft for the body to go through */
  int who;                           /* own thing index; -1 for the player */
  int* mouth;                        /* what body_move remembers for body_unstick, 2 words: 1 + the
                                        direction into the wall of the end whose hole the body is
                                        in, or 0; and where that end's plane is */
  int skip;                          /* thing to pass through, or -1 */
  int climb;                         /* step up onto things this high */
  int hit;                           /* out: bit d set if stopped in direction d */
  int under;                         /* out: what it rests on: a thing's index, -1 for the
                                        chamber, -2 for nothing, or GROUND_BUS - d for a bus
                                        that runs in direction d */
  int passed;                        /* out: 1 + the cleft it went into, or 0 */
};

/* Move by one tick of velocity. */
void body_move(struct Body* b);

/* Remember the hole a body is in, after it was moved by other means. */
void body_note(struct Body* b);

/* Whether a box of space is free of walls, solid things and buses. */
int body_free(int* lo, int* hi, int who, int skip);

/* Whether it is inside a wall or a solid thing. A bus does not count: it may
 * come up where somebody is, and they can walk out of it. */
int body_stuck(int* lo, int* hi, int who, int skip);

#define ALL_THINGS -2                /* as `skip`: only walls count */
#define STEP_UP 22938                /* climbed without jumping: 0.35 m */

/* If pos is inside something, move it to the nearest place in the same room
 * where it is not: out of the hole it was in, if that has closed, or else up to
 * a metre along one axis. If things leave no such place and it is inside a
 * wall, get it out of that at least. If it is only in a bus, put it on top if
 * that is no higher than a step. */
void body_unstick(struct Body* b);

/* Whether a point is in a room, and not in a wall or in glass. */
int body_in_room(int* p);

/* Extent of the solid parts of a thing, at most two. Returns how many. */
int thing_solids(int index, int lo[][3], int hi[][3]);

/* Carry an extent through a cleft; the result is sorted again. */
void warp_extent(int which, int* lo, int* hi, int* out_lo, int* out_hi);

#endif
