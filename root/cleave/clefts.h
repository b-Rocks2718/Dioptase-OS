#ifndef CLEAVE_CLEFTS_H
#define CLEAVE_CLEFTS_H
#include "render.h"

/* The two ends of the way through. An open end is an emerald-cut octagon, 1 m
 * wide and 2 m tall, flat on a wall; when both are open they are one place. */

#define CLEFT_HALF_W 32768           /* Q16 metres */
#define CLEFT_HALF_H 65536
#define CLEFT_CUT_W 9175             /* the corners cut off: 0.14 by 0.20 m */
#define CLEFT_CUT_H 13107

struct Cleft {
  int open;
  int fixed;                         /* belongs to the chamber, not the player */
  int age;                           /* ticks since it opened, for the animation */
  int pos[3];                        /* centre, Q16 */
  int dir;                           /* into the wall, 0..5 */
  int up;                            /* direction of its top */
  int right;                         /* to the right of someone facing it */
  int surf;
};

extern struct Cleft cleft[2];

/* Shut both ends, for a new chamber in which nothing takes up any wall yet. */
void cleft_reset(void);

/* From now on no end may cover the part of a wall that lies within lo..hi,
 * seen as side dir of the space in front of it. */
void cleft_avoid(int dir, int* lo, int* hi);

/* Open end `which` on side dir of the empty cell in front of pos, as near to
 * pos as it fits. up picks its orientation on floors and ceilings. Returns 1,
 * or 0 if there is no room or the wall does not take clefts. cleft_fits only
 * tells which of the two it would be. */
int cleft_place(int which, int* pos, int dir, int up);
int cleft_fits(int which, int* pos, int dir, int up);

/* Open an end exactly there, whatever the wall is made of. */
void cleft_force(int which, int* pos, int dir, int up);

void cleft_close(int which);

/* Put both ends back as they were in was[2], a copy of cleft[] made earlier in
 * the same chamber. */
void cleft_recall(struct Cleft* was);

/* Nonzero while the way through is open. */
int cleft_linked(void);

/* Advance the opening animation by a tick. */
void cleft_tick(void);

/* How far an end has opened, and how far the way through it has, Q16. What can
 * be seen grows from the middle; bodies can pass at once. */
int cleft_iris(int which);
int cleft_hole(void);

/* 1 + the end that a box of space sticks into, or 0. */
int cleft_touch(int* lo, int* hi);

/* The direction a x b, for directions 0..5 that are not parallel. */
int dir_cross(int a, int b);

/* Position of a point relative to an end: metres in front of its plane, to its
 * right, and towards its top. */
void cleft_local(struct Cleft* c, int* p, int* front, int* right, int* up);

/* Direction that dir becomes on the way through end `which`. */
int cleft_turn(int which, int dir);

#endif
