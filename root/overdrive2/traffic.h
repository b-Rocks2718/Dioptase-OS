#ifndef TRAFFIC_H
#define TRAFFIC_H
#include "game.h"

/* The others on the road (traffic.c). Rivals (rival.c) push them about as well as we do. */

#define OTHERS 12
struct Other {
  struct Car car;
  int there;
  int wait;                          /* beats until it is set down again */
  int lane;                          /* from the left of its road */
  int goal;                          /* the lane it wants to have */
  int blink;                         /* beats left of its blinker; it moves over at half of them */
  int slow;                          /* beats left of braking behind somebody */
  int thanks;                        /* beats left of its hazard lights: an answer */
  int angry;                         /* beats left of blowing its horn */
  int passed;                        /* it has just gone by us */
  int lost;                          /* beats since the way to it was too long to know */
};
extern struct Other others[OTHERS];

/* The first lamps of every ordinary car, in the order of figures.h. */
#define OTHER_HEAD 3
#define OTHER_TAIL 12
#define OTHER_BRAKE 48
#define OTHER_BLINK_L 0x140
#define OTHER_BLINK_R 0x280
#define OTHER_REVERSE 0x400
#define OTHER_CABIN 0x800

/* Take them all off the road; from now on there are up to `many` (-1: as before). */
void traffic_clear(int many);
/* For a while no more than `many`: the others drive on until they are out of sight. OTHERS ends it. */
void traffic_quiet(int many);
void traffic_beat(void);
void traffic_draw(struct Frame* f);
/* The middle of a lane of a road at a place, 16.16 m to the right of the road's middle. */
int lane_middle(struct Lie* lie, int lane);
/* What two cars do to each other: thrown aside, pushed on, stopped. `half`: half the length of b.
 * Returns how hard they met, 16.16 m a tick, 0: not at all; a shunt that hits counts as HIT_SHUNT. */
#define HIT_SHUNT 0x7FFFFFFF
#define HIT_SHUNTED 0x7FFFFFFE       /* the other one has thrown a aside */
int cars_meet(struct Car* a, struct Car* b, int half);
#endif
