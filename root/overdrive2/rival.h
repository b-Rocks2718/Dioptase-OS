#ifndef RIVAL_H
#define RIVAL_H
#include "game.h"

/* A duel (rival.c). Somebody bars the way and has to be beaten on a round of roads. What all of them have
 * in common is here: waiting at the roadside, the way round, keeping near us, lamps that tell what comes,
 * lamps that go out, the end; what makes each of them somebody is a file of his or her own (odette.c ...),
 * whose function is called once a beat and sets what follows below.
 *
 * The rules of the road hold for them, too: whoever is thrown or throws himself against a wall, a pillar
 * or an ordinary car loses a lamp. They never do anything that they have not shown before with their
 * lamps: rival_warn first, then the deed. */

#define RIVAL_ODETTE 1
#define RIVAL_BRAM 2
#define RIVAL_HAUL 3
#define RIVAL_TWINS 4
#define RIVAL_VEIT 5
#define RIVAL_SAL 6
#define RIVAL_SEVEN 7
#define RIVALS 8

#define PHASE_WAITS 0                /* at the roadside, until we come by or flash */
#define PHASE_DUEL 1
#define PHASE_BEATEN 2               /* rolls out, speaks, gives */
#define PHASE_GONE 3

/* What its lamps say, and how long before the deed at least: 0.7 seconds, more where one has to brake. */
#define WARN_NONE 0
#define WARN_LEFT 1                  /* blinker: will come over to that side */
#define WARN_RIGHT 2
#define WARN_BRAKE 3                 /* brake lights: will brake hard */
#define WARN_REVERSE 4               /* will come at us backwards */
#define WARN_DROP 5                  /* hazard lights: will drop something */
#define WARN_RAM 6                   /* high beam: comes from behind */
#define WARN_GEAR 7                  /* its engine pops: changes gear, slow and close to the edge */

struct Rival {
  int who;                           /* RIVAL_*, 0: nobody in this region (any more) */
  int phase;
  int beats;                         /* in this phase */
  int seen;                          /* beats since one sees its lamps on the glass */
  int most;                          /* lamps at the beginning of the duel, */
  int lamps;                         /* and now */
  int hurt;                          /* beats left in which it cannot lose another */
  struct Car car;
  int half;                          /* half its length, 16.16 m */
  /* Told by its own file, every beat: */
  int across;                        /* where it wants to be on the road, 16.16 m to the right of the middle */
  int speed;                         /* and how fast at most; bends make it slower by themselves */
  int open;                          /* any blow now throws it into the bank, and does not hurt us */
  int struck;                        /* it has got one: for its own file, which takes it back */
  int warn;                          /* WARN_* */
  int warned;                        /* beats for which that has been burning */
  int act;                           /* its own numbers: what it is doing, for how many beats, */
  int act_beats;
  int rest;                          /* beats until the next trick */
  int memory[8];                     /* anything else */
  /* How we lie to each other: */
  int gap;                           /* 16.16 m that we are ahead of it (negative: behind), ROAD_FAR */
  int aside;                         /* how far to its right we are */
  int away;                          /* beats since it saw us last */
};
extern struct Rival g_rival;

/* A region has been entered: is there somebody? */
void rival_open(void);
void rival_beat(void);
void rival_draw(struct Frame* f);
/* We have lost our last lamp in a duel, and it is on again: both stand where it began. 1 if so. */
int rival_again(void);
/* 0, 1, 2: how far the duel is: a third of its lamps each. */
int rival_stage(void);
int rival_duel(void);
/* We leave the region: a duel is over with that, and somebody says so. */
void rival_left(void);
/* Where on the road a car that wants to be `across` has to be so that it goes on along the round: near the
 * end of an edge only that part of it from which the next one goes on. */
int rival_way(struct Car* c, int across);

/* For their files: */
/* Say with the lamps what comes. When the same warning has burned for `beats`, returns 1. */
int rival_warn(int what, int beats);
/* A speed that keeps it `metres` before us (negative: behind us). */
int rival_keep(int metres);
/* Throw itself to a side (-1 to its left, 1 to its right) as far as the wall. */
void rival_swing(int side);
/* It loses a lamp: 1, or 0 when it is too early for that. */
int rival_lose(void);
/* Beats since that has last happened. */
int rival_burst(void);
/* Now a shunt would cost it a lamp: whoever is within reach and has not yet taken one off it sees the key for it.
 * `gap`: how far we are before the place to hit; `within`: how far to the side of it one may be. */
void rival_key(int gap, int within);
/* Whether somebody would be found at the roadside on this night, had he not been beaten yet. */
int rival_due(int who);
/* Whether we are beside it, before it or behind it, within so many metres and roughly in its lane. */
int rival_beside(void);
int rival_behind_us(int metres);
int rival_before_us(int metres);
/* Whether no hairpin comes right now: tricks that one escapes from by braking are not fair where everybody
 * has to brake. */
int rival_steady(void);

/* Each file's own: what it does in a beat of the duel; what the loss of a lamp does to it; what is drawn
 * besides its car (trailers, a second motorcycle), also while it waits. */
void odette_beat(struct Rival* r);
void odette_hit(struct Rival* r);
void odette_draw(struct Rival* r, struct Frame* f);
void bram_beat(struct Rival* r);
void bram_hit(struct Rival* r);
void bram_draw(struct Rival* r, struct Frame* f);
void haul_beat(struct Rival* r);
void haul_hit(struct Rival* r);
void haul_draw(struct Rival* r, struct Frame* f);
void twins_beat(struct Rival* r);
void twins_hit(struct Rival* r);
void twins_draw(struct Rival* r, struct Frame* f);
void veit_beat(struct Rival* r);
void veit_hit(struct Rival* r);
void veit_draw(struct Rival* r, struct Frame* f);
void sal_beat(struct Rival* r);
void sal_hit(struct Rival* r);
void sal_draw(struct Rival* r, struct Frame* f);
void seven_beat(struct Rival* r);
void seven_hit(struct Rival* r);
void seven_draw(struct Rival* r, struct Frame* f);
/* The last one is different from all others (seven.c): its lamps light up. */
void seven_open(void);
void seven_leads(struct Rival* r);
int seven_lit(void);                 /* bits: which of the six */
/* What a duel is like is only half of it; what the region does during it is in r_NAME.c. */
#endif
