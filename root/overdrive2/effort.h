#ifndef EFFORT_H
#define EFFORT_H
/* Drawing time excludes refresh waits. The parent alone samples the
 * completed order, once, before posting the next. Workers receive just
 * the selected reduction in the immutable frame. */
#include "frame.h"

#define EFFORT_WINDOW 8
#define SLOW_DRAW 47                 /* jiffies at 3000 Hz, leaving time to present */
#define QUICK_DRAW 38
#define CLEAR_BEATS 60               /* one second of spare time */

/* Disjoint windows give a new level a full trial before another step. */
struct Budget {
  int reduction;                     /* zero-initialized means full detail */
  int samples;
  int total;
  int clear;
};

/* Count only consecutive quick windows toward recovery. A stopped eye
 * keeps its detail indefinitely. A pin discards timing history so the
 * cost of a menu cannot affect the first moving picture. */
static int effort_next(struct Budget* b, int busy, int beats, int moving, int pin){
  if (!moving || pin){
    b->samples = b->total = b->clear = 0;
    if (pin) b->reduction = 0;
    return b->reduction;
  }
  b->total += fx_clamp(busy,0,4*SLOW_DRAW);
  b->clear += beats;
  if (++b->samples == EFFORT_WINDOW){
    if (b->total >= QUICK_DRAW*EFFORT_WINDOW) b->clear = 0;
    if (b->total > SLOW_DRAW*EFFORT_WINDOW){
      if (b->reduction < EFFORT_FULL) ++b->reduction;
    } else if (b->clear >= CLEAR_BEATS){
      if (b->reduction) --b->reduction;
      b->clear = 0;
    }
    b->samples = b->total = 0;
  }
  return b->reduction;
}
#endif
