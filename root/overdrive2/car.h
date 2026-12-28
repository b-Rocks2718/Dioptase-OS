#ifndef CAR_H
#define CAR_H
#include "road.h"

/* How a car drives. Everything is in the road's coordinates (struct Spot): so a bend, a slope, a
 * loop and a wall are the same arithmetic, and what the road does under the car comes in as two
 * numbers, how fast it turns to the right and how fast it rises out of itself.
 *
 * One tick is a sixtieth of a second; speeds are 16.16 metres a tick, so 60 m/s is 1.0. */

#define SPEED(n) ((n) * 65536 / 60)  /* metres a second */
#define PULL(n) ((n) * 65536 / 3600) /* metres a second in a second, a tick in a tick */

#define CRUISE SPEED(62)
#define RUSH SPEED(88)               /* in overdrive */
#define GRAVITY PULL(18)             /* jumps would look slow with the real one */
#define CAR_HALF CM(95)              /* half its width */
#define CAR_LONG CM(220)             /* half its length */

/* What somebody at the wheel does in a tick. */
struct Drive {
  int steer;                         /* -256 left .. 256 right */
  int gas;                           /* 0..256 */
  int brake;                         /* 0..256 */
  int drift;                         /* held */
  int rush;                          /* overdrive wanted */
  int shunt;                         /* -1, 1: pressed in this tick */
};

/* What has just happened to a car; the game makes noises and sparks of it and clears it. */
#define DID_LAND 1
#define DID_JUMP 2
#define DID_SCRAPE 4                 /* along a wall, every tick */
#define DID_HIT 8                    /* a wall, hard */
#define DID_KICK 16                  /* out of a drift */
#define DID_STAGE 32                 /* the charge has reached the next colour */
#define DID_SHUNT 64
#define DID_FALL 128                 /* over the edge */
#define DID_CROSS 256                /* a junction */
#define DID_END 512                  /* the road ends here */
#define DID_DRIFT 1024               /* began to */
#define DID_SLAM 2048                /* thrown or jumped sideways into a wall */

struct Car {
  struct Spot at;                    /* yaw: where its nose points */
  int course;                        /* where it goes, as at.yaw */
  int v;                             /* how fast */
  int climb;                         /* speed away from the surface */
  int wheel;                         /* the steering wheel, -256..256 */
  int slide;                         /* 0, or -1, 1: drifting to that side */
  int slip;                          /* how far the nose points into the bend, angle */
  int charge;                        /* of the drift, ticks at full angle */
  int kick;                          /* speed that a drift has given and that fades */
  int bar;                           /* overdrive left, 0..65536 */
  int rushing;                       /* ticks since it began, 0 not */
  int shunt;                         /* ticks left of a jump to the side, with its sign */
  int shunt_step;                    /* how far in each of them; 0: as far as a lane is wide */
  int shunt_wait;
  int stun;                          /* ticks without grip, after a blow */
  int push;                          /* thrown sideways: metres a tick to the right of the road, fading */
  int air;                           /* ticks in the air */
  int fall;                          /* ticks since it went over an edge */
  int grip;                          /* 256: ordinary tyres on dry asphalt */
  int magnets;                       /* holds on steel */
  int skirt;                         /* is carried by water when fast */
  int wing;
  int glides;                        /* ticks since it has unfolded, 0: folded */
  int planks;                        /* finds the planks over a gap, as ordinary cars do */
  int old;                           /* the old lamps burn: roads that are there only in their light carry */
  int top;                           /* its cruising speed */
  int valves;                        /* 0..6: with each of them overdrive burns more slowly */
  int hold;                          /* how well it holds in a drift, 256: as an ordinary one; 0: the same */
  int fastest;                       /* its speed in overdrive, 0: RUSH */
  int floats;                        /* no ground slows it, none is slippery */
  int did;                           /* DID_* */
  /* What one sees, following slowly: */
  int lean;                          /* to the side, angle */
  int dive;                          /* nose down (braking), angle */
  int sink;                          /* in its springs, 16.16 m */
  int turned;                        /* the wheels, angle */
  struct Lie lie;                    /* of the place where it is now */
};

#define RUSH_LEAST 6000              /* of overdrive (Car.bar): less does not catch */
#define STAGES 3
/* Ticks of charge from which each colour burns. */
extern short g_stage[STAGES];
/* 0..3 for a car's charge. */
int car_stage(struct Car* c);

/* Set a car down, at rest. */
void car_place(struct Car* c, int edge, int along, int across, int back);
void car_tick(struct Car* c, struct Drive* d);
/* Its axes in the world, with its lean, dive and drift: 2.14. */
void car_axes(struct Car* c, int* ahead, int* right, int* up);
/* What somebody who only wants to follow the road, `across` metres (16.16) right of its middle, at a
 * speed, does. */
void drive_follow(struct Car* c, struct Drive* d, int across, int speed);
/* How fast a car can be here so that it still gets round everything within the next hundred and fifty
 * metres, when it can be pushed sideways by `pull` (as PULL). */
int drive_most(struct Car* c, int pull);
#endif
