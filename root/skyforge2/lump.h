#ifndef LUMP_H
#define LUMP_H
#include "game.h"

/* What falls (lump.c): bombs. */

struct Lump {
  int x;                             /* 16.16 m */
  int y;
  int z;
  int vx;                            /* a beat */
  int vy;
  int vz;
  int load;                          /* how heavy it is: LOAD_BASE makes a large crater; 0: free */
  int fast;                          /* how fast it was when it was let go */
  int age;
  int by;                            /* who let it go: a slot of the targets */
};
#define LUMPS 12
extern struct Lump g_lump[LUMPS];

void lumps_open(void);
/* One is let go: by whom, from where, 16.16 m and a beat; how heavy. NONE if there are too many. When it lands it hurts everybody round it (HOW_BOMB). */
int lump_new(int by, int x, int y, int z, int vx, int vy, int vz, int load);
void lumps_beat(void);
/* A ring on the ground, `reach` metres round a place, each piece at the height of its own land or water, or all at `level` (16.16 m) if
 * that is not 0. kind: STROKE_* (frame.h). */
void ring_draw(struct Frame* f, int x, int y, int level, int reach, int colour, int kind);
/* The lumps, and the ring on the ground where one would come down now. */
void lumps_draw(struct Frame* f);

/* Where a lump that is let go now would come down, 16.16 m; 0 if it takes too long. */
int lump_aim(int* at);

/* Set by whoever wants to know of every lump before it reaches the ground (giants): given one, says 1 if it has hit
 * something and is used up. NULL: nobody. */
extern int (*g_lump_hits)(struct Lump* l);

#endif
