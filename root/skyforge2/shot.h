#ifndef SHOT_H
#define SHOT_H
#include "target.h"

/* What flies through the air to hurt somebody (shot.c), and our own weapons. */

#define SHOT_GUN 0                   /* a tracer, straight */
#define SHOT_MISSILE 1               /* follows its target */
#define SHOT_SWARM 2                 /* a small one */
#define SHOT_ROCKET 3                /* large, straight, burns */
#define SHOT_BOMB 4                  /* falls */
#define SHOT_TORPEDO 5               /* falls, then digs a trench along its course */
#define SHOT_FLAK 6                  /* bursts at the height it was set to */
#define SHOT_SHELL 7                 /* of a tank or ship: an arc */
#define SHOTS 224
#define SHOT_GRAVITY PER_BEAT(33)     /* SHELL, BOMB and TORPEDO subtract this before moving */
#define ROLL_NOW 50                  /* beats before a seeker is here: the picture says ROLL!, and from now on a roll shakes it off */

void shots_open(void);
void shots_beat(void);
void shots_draw(struct Frame* f);
/* A line on the ground that is part of a sight: `wide` at the one end, `narrow` at the other, 1/256 m. over: nothing hides it. */
void sight_line(struct Frame* f, int* a, int* b, int wide, int narrow, int ink, int over);
/* A new one, from a slot of the list of targets (or NONE), at a place, with a speed a beat; `at`: whom it follows, a height
 * for flak, else NONE. */
int shot_new(int kind, int by, int x, int y, int z, int vx, int vy, int vz, int at);
/* Whether somebody on the ground may send a seeker after us now: never one close upon another, whoever has sent it. */
int seeker_may(void);
/* Whether a Needle may open fire at us now; whoever asks and may, does. */
int needle_may(void);
/* Where to aim from a place with shots of this speed (16.16 m a beat, over the shooter's own v) to hit a target. Beats until
 * it is there, 0: never. */
int shot_lead(int* from, int* v, int speed, int t, int* at);
/* Everybody within `reach` of a place is hurt, less the farther off. */
void shot_blast(int x, int y, int z, int reach, int much, int by, int how);

/* ---- What we carry ---- */

#define ARM_MISSILES 0
#define ARM_BOMBS 1
#define ARM_SWARM 2
#define ARM_LANCE 3
#define ARM_TORPEDO 4
#define ARM_HAMMER ARM_TORPEDO
#define ARMS 5

/* Our weapons and the sight. */
struct Arms {
  int heat;                          /* 0..256: of the guns */
  int hot;                           /* beats that they still have to cool */
  int special[2];                    /* ARM_* */
  int left[2];                       /* how many shots */
  int back[2];                       /* beats until there is one more */
  int which;                         /* 0 or 1 */
  int target;                        /* whom we have chosen, a slot or NONE */
  int hidden;                        /* 1: a hill stands before him, 2: he is behind his shield: no lock, no aim */
  int foe;                           /* who has hit us last or sent something after us, a slot or NONE, */
  int foe_at;                        /* and when */
  int locked[4];                     /* whom the next salvo will follow */
  int tone;                          /* 0..256: how near a lock is; for the ears */
  int warned;                        /* beats until a seeker or a rocket arrives, 0: nothing */
  int threat;                        /* somebody opens to fire one at us: beats until it would arrive; for one beat */
  int flares;                        /* charges remaining in the decoy dispenser */
  int flares_back;                   /* beats accumulated towards the next charge */
  int aim[3];                        /* where our guns would hit the chosen one: 16.16 m */
  int aims;                          /* whether that means something */
  int kick;                          /* beats since the last shot of ours that hit, counting down: the click */
  int refused;                       /* beats since somebody wanted a seeker without a lock, counting down */
  int cuts;                          /* bits of the mission's marks that a torpedo let go now would cut through */
  int pinged;                        /* beats since our guns did nothing to somebody's armour, counting down */
};
extern struct Arms arms;
void arms_open(int first, int second);
void arms_beat(struct Stick* s);
int arms_reload(int arm);            /* beats until there is one more of a special weapon, 0: it has no number */
void arms_fill(void);                /* everything full again */
void sight_on(int slot);             /* somebody can be hurt from now on for a short time: he is chosen, unless one like him is already */

#endif
