#ifndef FIREDAMP_PATH_H
#define FIREDAMP_PATH_H
#include "../../hero.h"

/* Finds a way through a stratum with nothing but the keys: it tries out what Wick
 * would do (hero_tick) for one choice of keys after the other, in the world as it
 * is at the moment, and keeps those that bring it closer to the goal. What it
 * finds can be played, so it proves that a place can be got at with the gifts
 * Wick has. */

/* Keys that stay the same for some ticks. */
struct Stroke {
  signed char x;                     /* as in struct Pad */
  signed char y;
  signed char leap;                  /* pressed at the beginning, */
  signed char hold;                  /* or held on */
  signed char dash;                  /* pressed at the beginning */
  short ticks;
  int at_x;                          /* where Wick is at the end of them, 1/256 cells */
  int at_y;
};

#define PATH_NONE 0                  /* there is no way at all, not even through the air */
#define PATH_PART 1                  /* only a part of the way was found */
#define PATH_WHOLE 2

/* May it dash? Everything else a hero can do is in struct Hero. */
extern int path_dash;
extern int path_far;                 /* steps that were left at the end of the last way */

/* The last plan leads through something that burns: which way it is from (x, y),
 * 1/256 cells, as keys. Returns 0 if nothing is in the way there. */
int path_blocked(int x, int y, int* dx, int* dy);

/* Plan a way from where `from` is to within `near` cells of (x, y), cells. Writes
 * at most `most` strokes and sets *count. */
int path_plan(struct Hero* from, int x, int y, int near, struct Stroke* out, int most, int* count);

#endif
