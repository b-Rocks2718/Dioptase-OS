#ifndef BODY_H
#define BODY_H
#include "game.h"

/* Loose bodies: boxes, barrels, balls, wheels, carts. Upright cylinders for whoever runs into
 * them, that fall, slide, roll and can be stood on. */

struct Loose {
  short kind;                        /* LOOSE_*, 0 free */
  short thing;                       /* number of its thing, or -1 */
  int x;                             /* the middle of its foot */
  int y;
  int z;
  int px;
  int py;
  int pz;
  int vx;
  int vy;
  int vz;
  int yaw;
  int roll;                          /* how far it has rolled, an angle */
  int spin;
  short zone;
  short ground;
  short frozen;                      /* ticks of what signs have done */
  short burning;
  short lifted;
  short held;                        /* number of the creature that carries it, + 1 */
  short thrown;                      /* ticks since somebody pushed it: it hurts whom it hits */
  short by;                          /* who did, BY_* */
  int asleep;                        /* 1: lies still and is not worked out */
  int life;                          /* ticks left, for what does not last; 0: for good */
  int rise;                          /* how far a pillar still has to come up, 16.16 m */
};
#define LOOSE_CRATE 1
#define LOOSE_BARREL 2
#define LOOSE_BALL 3
#define LOOSE_WHEEL 4                /* as large as a man, of an ore cart */
#define LOOSE_CART 5                 /* on rails: goes only along them */
#define LOOSE_STONE 6
#define LOOSE_FLOE 7                 /* ice on water: stays where it is, for a while */
#define LOOSE_PILLAR 8               /* grown out of the floor by RISE */
#define LOOSE_LEDGE 9                /* and out of a wall */
#define LOOSE_KINDS 10
#define LOOSE_MAX 40
extern struct Loose loose[LOOSE_MAX];

/* Per-kind figure, cylinder size, weight, and physical traits of a loose body, indexed by LOOSE_*. */
struct LooseKind {
  short fig;
  short radius;                      /* units */
  short height;
  short weight;                      /* 1 a crate .. 4 a cart */
  short rolls;
  short burns;
};
extern struct LooseKind g_loose[LOOSE_KINDS];

struct Loose* loose_new(int kind, int x, int y, int z, int yaw, int thing);
void loose_tick(void);
void loose_draw(struct Frame* f);
void loose_clear(void);
/* Give it a speed; it wakes. */
void loose_push(struct Loose* b, int vx, int vy, int vz, int by);
int loose_sign(struct Loose* b, int sign, int x, int y, int z, int by);
/* For clip.c: which is in the way of a cylinder, nearer than *part; its normal. */
int bodies_sweep(int* from, int* to, int radius, int low, int high, int* part, int* n);
/* The nearest within reach of a place, or -1. */
int loose_near(int x, int y, int z, int reach);

#endif
