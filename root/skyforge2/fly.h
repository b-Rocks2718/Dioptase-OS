#ifndef FLY_H
#define FLY_H
#include "land.h"

/* How we fly (fly.c): fast, tightly, without falling out of the sky. A speed that one sets with two keys, a nose that goes
 * where the hands say and comes back level by itself, ground that carries whoever comes near it, a roll that lets
 * everything miss, a half loop. Beats of a sixtieth of a second. */

#define PER_BEAT(cm) ((cm) * 65536 / 6000)     /* cm a second to 16.16 m a beat */
#define CRUISE PER_BEAT(9000)
#define BOOST PER_BEAT(15500)
#define BRAKE PER_BEAT(5500)
#define DIVE PER_BEAT(12000)         /* fast enough for everything that needs speed */
#define FASTEST PER_BEAT(24000)

#define SKIM M(6)                    /* the height at which the ground carries */
#define BELLY M(2)                   /* from our plane's middle to the ground when it lies on it */
#define BOOST_MOST 240               /* beats of boost, */
#define BOOST_BACK 2                 /* of which one comes back in so many beats */
#define ROLL_BEATS 26                /* nothing hits us so long */
#define ROLL_REST 34
#define LOOP_BEATS 52

/* What the hands want. */
struct Stick {
  int turn;                          /* -256 left .. 256 right */
  int climb;                         /* -256 down .. 256 up */
  int down;                          /* the angle under which something lies at which we dive, below 0; 0: we do not */
  int push;                          /* boost */
  int brake;
  int roll;                          /* -1, 1: now, to that side */
  int loop;                          /* 1: now */
  int flare;                         /* 1: now */
  int fire;
  int special;                       /* 1: held; 2: it has just gone down */
  int swap;                          /* 1: now */
  int next;                          /* 1: now */
};

/* Our plane. */
struct Bird {
  int x;                             /* 16.16 m */
  int y;
  int z;
  int speed;                         /* along its path, 16.16 m a beat */
  int yaw;                           /* 65536 to the turn */
  int climb;                         /* its path's angle over the horizon, the same units, signed */
  int bank;                          /* leaning, positive to the right */
  int nose;                          /* how far the nose is ahead of the path: for the eye only */
  int turning;                       /* how fast it turns, units a beat, positive to the left */
  int lift;                          /* what the air does to it, 16.16 m a beat */
  int boost;                         /* beats of it left */
  int pushing;                       /* beats since the push began, 0: none */
  int braking;                       /* likewise */
  int slides;                        /* the speed that it keeps while its brake only throws it into a bend (a race), 0: it brakes */
  int rolling;                       /* beats left */
  int roll_way;                      /* -1 left, 1 right */
  int roll_rest;                     /* beats until the next one */
  int looping;                       /* beats left of a half loop */
  int above;                         /* height over ground or water, 16.16 m */
  int skims;                         /* 0..256: how much the ground carries */
  int swims;                         /* it can fly under water */
  int under;                         /* it is under water: how deep, 16.16 m */
  int bump;                          /* set for a beat when it has touched something: 1 slid, 2 hit hard */
  int nose_x;                        /* its path, 2.14 */
  int nose_y;
  int nose_z;
  /* What a plane can: 256 is as the numbers above say (hangar), */
  int quick;                         /* its speeds */
  int nimble;                        /* its turns */
  /* and what a race puts on top. */
  int extra;                         /* speed added, 16.16 m a beat; dies away */
  int grip;                          /* 256 as normal: how tightly it turns */
};

/* One beat. */
void fly(struct Bird* b, struct Stick* s);
/* The axes of its body, 2.14: ahead, right, up. */
void bird_axes(struct Bird* b, int* ahead, int* right, int* up);

#endif
