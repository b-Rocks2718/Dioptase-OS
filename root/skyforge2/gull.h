#ifndef GULL_H
#define GULL_H
/* The Leviathan. The mission owns the three checkpoints. Every target
 * and every joint is driven from one pose, including in a host flight. */
#include "target.h"
#define GULL_QUAY 0
#define GULL_AIR 1
#define GULL_DIVE 2
#define GULL_GONE 3
#define GULL_MARKS 4

/* Public instruments for the mission, camera and pilot. */
struct Gull {
  int stage;
  int since;
  int body[3];
  int yaw;
  int mark[GULL_MARKS];              /* real target slots or NONE */
  int hits;
  int shields;                      /* bits of the surviving pylons */
  int aim[3];                        /* landing point of the next strike */
  int warning;                       /* beats left before it lands */
  int trapped;
  int leaving;
  int missed;                        /* the last dive came to nothing: 1: we were too high, 2: there was nothing to run into; the mission clears it */
};
extern struct Gull gull;
/* Begin at a checkpoint, optionally showing the long first glide. */
void gull_open(int stage, int arrive);
/* While it dives: whether it will run into the ground. 0: we are too high, 1: low enough, but the ground is flat, 2: it will. */
int gull_bait(void);
/* A beat of its end, while the film runs: it goes down in the sea, burning. */
void gull_sinks(void);
/* Release the targets before abandoning or restarting this encounter. */
void gull_shut(void);
/* Advance the articulated body and its gusts. */
void gull_beat(void);
/* Draw the current pose including any shards still sailing. */
void gull_draw(struct Frame* f);
#endif
