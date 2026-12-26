#ifndef CLEAVE_CLEFTS_H
#define CLEAVE_CLEFTS_H
#include "render.h"

/* Ends of passages. Each is a rectangle or an emerald-cut octagon, flat on a
 * wall, and leads to its mate: what goes in at one comes out at the other, and
 * if the two differ in size, so many times larger or smaller. Ends 0 and 1 are
 * the player's; the others belong to the building. */

#define MAX_ENDS 44
#define END_PLAYER 2                 /* ends below this one are the player's */

/* Ends in white stone are cut to the class of the stone: the width is 2^class
 * metres and the height twice that. */
#define CLASS_MIN -1
#define CLASS_MAX 2
#define SIZE_MIN -2                  /* bodies are 2^size times as large as in the beginning */
#define SIZE_MAX 2

/* One end of a passage: the player's, or one that belongs to the building. */
struct Cleft {
  int open;
  int fixed;                         /* the player cannot move it */
  int age;                           /* ticks since it opened, for the animation */
  int pos[3];                        /* centre, Q16 */
  int dir;                           /* into the wall, 0..5 */
  int up;                            /* direction of its top */
  int right;                         /* to the right of someone facing it */
  int size;                          /* exponent of the scale it is made in */
  int half_w;                        /* Q16 metres */
  int half_h;
  int cut_w;                         /* the corners cut off */
  int cut_h;
  int bare;                          /* has no frame and no film: just a hole */
  int one_way;                       /* a way out of a fork: nobody goes back in */
  int fork;                          /* the way into one: number of the second way out, or -1 */
  int mate;                          /* the end it leads to */
  int number;                        /* of a passage of the building; the same for both its ends */
  int slot;                          /* that it is in */
  struct Warp warp;                  /* to the other side, valid while that is open */
};

extern struct Cleft cleft[MAX_ENDS];
extern int nends;                    /* ends in use are below this */

/* Forget everything in a slot: its passages, the player's ends if they are
 * there, and what takes up its walls. Before the region in it goes away. */
void cleft_forget(int slot);

/* The windows and mirrors of a region that has just been loaded. */
void cleft_windows(int slot);

/* From now on no end may cover the part of a wall that lies within lo..hi,
 * seen as side dir of the space in front of it. */
void cleft_avoid(int dir, int* lo, int* hi);

/* A passage of the building: an end `wide` by `tall` metres (Q16) before it is
 * scaled by 2^size, shut for the time being. Returns its number in cleft[], or
 * -1 if there are too many. cleft_join makes two of them mates; if one is wider
 * or higher than the other it shrinks. */
int cleft_add(int* pos, int dir, int up, int size, int wide, int tall, int bare);
void cleft_join(int a, int b);
void cleft_show(int which, int open);

/* Open the player's end `which` on side dir of the empty cell in front of pos,
 * as near to pos as it fits. up picks its orientation. Returns 1, or 0 if there
 * is no room or the wall does not take clefts. cleft_fits only tells which of
 * the two it would be. */
int cleft_place(int which, int* pos, int dir, int up);
int cleft_fits(int which, int* pos, int dir, int up);

/* The class of end that the stone at a place takes, 0 if it takes none. */
int cleft_class(int* pos, int dir, int up);

/* Open an end of the player's exactly there, whatever the wall is made of. */
void cleft_force(int which, int* pos, int dir, int up, int size);

void cleft_close(int which);

/* Put the player's ends back as they were in was[END_PLAYER], a copy of cleft[]
 * made earlier in the same region. */
void cleft_recall(struct Cleft* was);

/* Nonzero while end `which` leads somewhere, and while the player's two do. */
int cleft_leads(int which);
int cleft_linked(void);

/* Whether a body of this size (exponent) may pass at all: it must not become
 * larger or smaller than there is. */
int cleft_lets(int which, int size);

/* Advance the opening animation by a tick. */
void cleft_tick(void);

/* How far an end has opened, and how far the way through it has, Q16. What can
 * be seen grows from the middle; bodies can pass at once. */
int cleft_iris(int which);
int cleft_hole(int which);

/* 1 + the end that a box of space sticks into, or 0. */
int cleft_touch(int* lo, int* hi);

/* 1 + the end, leading somewhere, that a point on side dir of a wall is in, or
 * 0. */
int cleft_at(int* p, int dir);

/* The direction a x b, for directions 0..5 that are not parallel. */
int dir_cross(int a, int b);

/* Position of a point relative to an end: metres in front of its plane, to its
 * right, and towards its top. */
void cleft_local(struct Cleft* c, int* p, int* front, int* right, int* up);

/* Direction that dir becomes on the way through end `which`. */
int cleft_turn(int which, int dir);

/* The motion that takes what is in front of end a to the same place in front of
 * end b, and the direction that a motion makes of another one. */
void cleft_across(int a, int b, struct Warp* go);
int warp_dir(struct Warp* go, int dir);

#endif
