#ifndef GIANT_H
#define GIANT_H
#include "game.h"
#include "lump.h"

/* The giants (giant.c, and a file for each). They are part of the land and are fought with it. What is the same for all of
 * them stands here: who is awake, the blow that is coming, being open and being hit, stages, beginning again.
 *
 * Rules for all of them:
 *   - every blow is announced by something one sees and hears at least 42 beats (0.7 s) before, always the same thing;
 *   - it can only be hit while it is open, and one sees that it is; every hit flashes, sounds, throws up sand, and changes
 *     something on it for good;
 *   - three stages; what helped in the first is not enough in the next;
 *   - whoever falls stands up again near it within three seconds and it begins at the stage before last at the worst;
 *   - whoever flies away is let go: it lies down again. */

struct Giant {
  int who;                           /* GIANT_*, NONE: all sleep */
  int thing;                         /* its thing: where it lives */
  int act;                           /* what it does: a number of its own; 0: nothing yet */
  int beat;                          /* since it began to do that */
  int stage;                         /* 0, 1, 2 */
  int hits;                          /* still to be landed in this stage */
  int open;                          /* beats left in which it can be hit */
  int flash;                         /* beats since the last hit, counting down from 24 */
  int tries;                         /* how often one has begun */
  int over;                          /* beats since the end of the fight, 0: it goes on */
  int x;                             /* 16.16 m: whatever its file means by it */
  int y;
  int z;
  int yaw;
  int seen;                          /* beats that one has been near it */
  int door[4];                       /* where one stands up after a fall: x, y, height over the ground, yaw */
};
extern struct Giant g_giant;

/* What each of them has to give (giant.c has the table). */
struct GiantKind {
  void (*wake)(void);                /* somebody has come near: set act, door ... */
  void (*beat)(void);
  void (*draw)(struct Frame* f);     /* also while it sleeps or after its end, whenever its place is near: look at g_giant.who */
  int (*hit)(struct Lump* l);        /* a lump flies: has it hit something? (then giant_hit() if that hurts) */
  short reach;                       /* metres from its thing at which it wakes */
  short leash;                       /* and at which it gives up */
  short music;                       /* MUSIC_* */
};

void giants_open(void);
void giants_beat(void);
void giants_draw(struct Frame* f);
/* A giant is awake and its fight not over. */
int giant_fights(void);
/* Do something else from now on. */
void giant_act(int act);
/* Wake a giant explicitly (for provoked or roaming giants) or put it back to sleep. */
void giant_wake(int who);
void giant_sleep(void);
/* It has been hit while it was open: flash, sound, the next stage or the end. 1 if that was the last one of a stage. */
int giant_hit(int x, int y, int z);
/* A place at which it can be hurt, said anew with every beat, k 0..3, `reach` metres: guns, missiles and bombs find it there
 * (target.h). 1 in the beat in which enough has been done to it for one hit (a second of guns, two missiles): then do what
 * its file does when a bomb hits (giant_hit and what follows). While it is not `open`, shots ring off. */
int giant_spot(int k, int x, int y, int z, int reach, int open);
/* How much of the next hit has been done to that place already, 0..255. */
int giant_harm(int k);
/* The hits that a stage needs. */
void giant_stage(int stage, int hits);
/* We have fallen: back to its door. 1 if there is one. */
int giant_again(void);
/* How far we are from a place, metres; on the map, and in the air. */
int us_far(int x, int y);
int us_near(int x, int y, int z);
/* And from the edge of the land, metres; negative beyond it. */
int us_inside(void);
/* Whether a lump is within `reach` metres of a place. */
int lump_near(struct Lump* l, int x, int y, int z, int reach);

/* One file each. */
void mouth_wake(void);
void mouth_stage(int stage);
void mouth_beat(void);
void mouth_draw(struct Frame* f);
int mouth_hit(struct Lump* l);
void tower_wake(void);
void tower_beat(void);
void tower_draw(struct Frame* f);
int tower_hit(struct Lump* l);
void bell_wake(void);
void bell_beat(void);
void bell_draw(struct Frame* f);
int bell_hit(struct Lump* l);
void queen_wake(void);
void queen_beat(void);
void queen_draw(struct Frame* f);
int queen_hit(struct Lump* l);
void king_wake(void);
void king_beat(void);
void king_draw(struct Frame* f);
int king_hit(struct Lump* l);

#endif
