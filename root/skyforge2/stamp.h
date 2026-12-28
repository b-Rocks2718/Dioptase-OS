#ifndef STAMP_H
#define STAMP_H
/* One-metre detail over the four-metre land. Only the game thread changes visibility,
 * strictly between batches of readers on the workers, in sequentially consistent memory. */
#include "land_format.h"

/* Absolute height in map units (zero means uncovered), SSRRGGBB, and packed wall pattern. */
struct StampCell {
  int height;
  unsigned colour;
  int wall;
};

/* Reserve shared state at land_open before the workers start. */
int stamp_init(void);
/* Restore the rise already counted in the coarse ground, during block unpacking. */
void stamp_lift(int at, int height);
/* Keep the original height of level stamps centred in a freshly decoded block. */
void stamp_bases(int block);
/* Fine ground before adding stamp detail. For the rest of the game use g_ground. */
int stamp_ground(int at);
/* Hide one map cell after cutting or burying. Show a deferred stamp by file index.
 * Caller marks the changed rectangle for relief afterwards. */
void stamp_gone(int at);
/* Fill n consecutive cells in window k (0..3), x,y in that window's coordinates.
 * Caller owns the array. Returns zero if empty, in which case ignore out. */
int stamp_row(int k, int x, int y, int n, struct StampCell* out);
/* Whether any stamp touches these cells of the map, inclusive. */
int stamp_near(int x0, int y0, int x1, int y1);

#endif
