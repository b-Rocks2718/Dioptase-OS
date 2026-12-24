#ifndef FIREDAMP_BEAST_H
#define FIREDAMP_BEAST_H
#include "grip.h"

/* Enemies: what all of them have in common. Each kind adds a function that lets
 * it act for one tick and one that draws it; stratum1.c has the first of them. */

#define BEASTS 64                    /* a bit for each in two words */
#define KINDS 88                     /* a bit for each in saved.met: whether Wick knows all about it, because he has beaten one or has read
                                      * its line */

struct Beast;

/* What is true for every beast of a kind. beast_kind fills in what it is given
 * and leaves the rest 0. */
struct Kind {
  char* name;                        /* in the maps, at most 15 letters */
  int life;
  int radius;                        /* 1/256 cells: where it can be hit, and where it touches */
  int room;                          /* 1/256 cells to each side that KIND_ROOM keeps free; 0: its radius */
  int touch;                         /* harm in points when it touches the hero */
  int embers;                        /* it leaves behind */
  int motes;                         /* bits of flame it leaves behind, 4 points each */
  int voice;                         /* the pitch at which it cries out when it is hurt, see sound_play; 0: by its radius */
  int top;                           /* cells from its middle up to where what is left of its life is shown, and what key E does to it;
                                        0: just above its radius */
  int weak;                          /* bits of the hues that do it double harm */
  int proof;                         /* and of those that do it a quarter */
  int flags;
  void (*begin)(struct Beast* b);    /* when it appears; may be NULL, like all below but think and draw */
  void (*think)(struct Beast* b);
  void (*draw)(struct Beast* b);
  int (*ends)(struct Beast* b);      /* its life is used up: returns 1 if it stays for an end of its own, with one point of life,
                                        until it takes that itself */
  void (*dies)(struct Beast* b);     /* instead of the usual end */
  int (*struck)(struct Beast* b, int points, int hue, int x, int y);  /* returns the harm that gets through */
  int (*touches)(struct Beast* b, int x, int y, int r);               /* is a circle in it? The number of the part + 1; instead of radius */
  char* (*use)(struct Beast* b, int now);                             /* what key E does to it when Wick is beside it, as text for the
                                                                         screen, or NULL for nothing; if now is not 0 it does it */
  char* line;                        /* how one can tell what it is about to do, and what helps against it. Nobody is told that who has
                                        not paid for it: it is there to be read once such ones have cost him a good deal of flame,
                                        or his fire has done nothing to them again and again, and he has not beaten a single one
                                        yet (teach.h). Of a great one: the same, from the third fight with it on */
  int number;                        /* which kind it is: set by beast_kind */
};
#define KIND_BOSS 1                  /* always awake, not frozen or thrown about, no drops of its own */
#define KIND_FLIES 2                 /* knocked away further */
#define KIND_WET 4                   /* fire does not stay on it */
#define KIND_DAMP 8                  /* made of the Damp: bright light hurts it, gloom does not */
#define KIND_CALM 16                 /* does not count as a fight */
#define KIND_HIDDEN 32               /* no aim is taken at it, until b->shown is set */
#define KIND_SWIMS 64                /* water is no obstacle */
#define KIND_ROOM 128                /* it wants room for itself: such ones do not walk or fly in each other, and those that walk
                                      * press Wick aside, who would else stand in them */
#define KIND_FIRM 256                /* holds on to its place: no blow moves or stuns it */
#define KIND_PACED 512               /* a great one whose own `struck` sees to it that it does not fall in a moment, see beast_bears */
#define KIND_AWAKE 1024              /* acts however far from the picture it is; others sleep there */

/* An enemy: where it is, how it holds on, and what it is up to. What a to f mean is up
 * to its kind. */
struct Beast {
  struct Kind* kind;                 /* NULL: a free place */
  int x;                             /* 1/256 cells */
  int y;
  int vx;
  int vy;
  int nx;                            /* away from the surface it holds on to, length 256 */
  int ny;
  int facing;                        /* -1 or 1 */
  int life;
  int most;
  int state;                         /* the kind's own */
  int timer;                         /* ticks in this state */
  int age;
  int a;                             /* the kind's own */
  int b;
  int c;
  int d;
  int e;
  int f;
  int flash;                         /* 0..15, after a blow */
  int burning;                       /* ticks left */
  int burn_hue;
  int chill;                         /* how cold it has got; from CHILL_FROZEN on it cannot move */
  int stun;                          /* ticks for which it does nothing */
  int steady;                        /* and for which nothing dazes it again, see beast_daze */
  int home_x;
  int home_y;
  int thing;                         /* which of the map's things it is, or -1 */
  int far;                           /* cells to the hero */
  int sees;                          /* nothing firm is between them */
  int shown;
  int chain;                         /* its chain, or -1 */
  int doomed;                        /* it has taken more than it could bear */
  int bore;                          /* a great one: what it has taken of late, 1/64 points, see STANDS in beast.c */
  int mark;                          /* MARK_, one of those in the deep shaft that stand out among their kind; or 0 */
  int told;                          /* ticks for which what is left of its life shows above it, after a blow */
  int cried;                         /* how old it was when a blow last made it cry out */
  int spent;                         /* a thing that has done what it was there for: fire goes past it */
  int hunts;                         /* it has come for him, with a wave of a fight behind bars or to the aid of a great one:
                                        it neither sleeps nor waits to be found */
};
#define MARK_STOUT 1                 /* hard to kill */
#define MARK_SWIFT 2                 /* half as fast again */
#define MARK_BURSTING 3              /* goes up when it dies */
#define MARK_RICH 4                  /* full of embers */
#define CHILL_FROZEN 120
extern struct Beast* beasts;         /* BEASTS */

/* Room for them and for the chains; -1 if there is none. */
int beast_init(void);

/* Which of them it is. */
int beast_number(struct Beast* b);

/* Register a kind. Its functions can be set in what is returned. */
struct Kind* beast_kind(char* name, int life, int radius, int touch, void (*think)(struct Beast* b), void (*draw)(struct Beast* b));

/* Take all beasts away. Put one somewhere; returns NULL if there is no room or
 * no such kind. */
void beast_clear(void);
struct Beast* beast_spawn(char* name, int x, int y);
/* The life with which one of a kind begins: a great one's by how hard the game is
 * set, and without what lost fights have cost it. */
int beast_life(struct Kind* k);

void beast_tick(void);
void beast_draw(void);

/* ---- For those who write kinds ---- */

/* Go into another state: timer starts at 0. */
void beast_go(struct Beast* b, int state);

/* Move along the surface it holds on to, `ride` above it, in the direction it
 * faces. Returns 0 if there is nothing to hold on to: it falls. */
int beast_crawl(struct Beast* b, int ride, int speed);

/* Turn so that crawling leads to the hero. */
void beast_toward(struct Beast* b);

/* Fly through the air with its speed, and gravity if `heavy`; returns 1 when it
 * meets a surface, whose direction is then in nx, ny. It is kept `ride` away. */
int beast_fall(struct Beast* b, int ride, int heavy);

/* Fly towards a velocity, at most `gain` more per tick, around walls. */
void beast_fly(struct Beast* b, int vx, int vy, int gain, int ride);

/* The velocity that brings something thrown now to the hero: straight on with a
 * speed, or in an arc with this gravity in so many ticks. */
void beast_aim(struct Beast* b, int speed, int* vx, int* vy);
void beast_lob(struct Beast* b, int gravity, int ticks, int* vx, int* vy);

/* He has lost so many points of flame: it is found out to whom (flame_hurt says it). */
void beast_blame(int points);

/* Hurt the hero if it is within r of a place. Returns whether it was. */
int beast_strike(int x, int y, int r, int points);

/* ---- Harm ---- */

/* A blow of a hue at (x, y), coming with a velocity. Returns 1 if it dies.
 * beast_took: the points that got through; 0 if it did not feel the blow. */
int beast_harm(struct Beast* b, int points, int hue, int x, int y, int vx, int vy);
extern int beast_took;

/* What counts of a blow to a great one: it is not felled in a moment, whatever comes together
 * against it. beast_harm asks this for all but those of KIND_PACED; whoever takes harm off a
 * life itself asks too. */
int beast_bears(struct Beast* b, int points);

/* It does nothing for so many ticks, unless it has only just come round: nobody can be kept
 * from acting for good. */
void beast_daze(struct Beast* b, int ticks);

/* Everything within r of a place, less towards the edge. */
void beast_harm_around(int x, int y, int r, int points, int hue);

/* The same, but only for those with nothing firm between them and the place. */
void beast_harm_wave(int x, int y, int r, int points, int hue);

/* Is there nothing firm between two places? */
int beast_way(int x0, int y0, int x1, int y1);

/* The first beast that a circle touches, not counting those whose bits are set
 * in the two words of mask; returns its number or -1. */
int beast_at(int x, int y, int r, int* mask);

/* The best one to aim at from a place: near, and near the direction (dx, dy) of
 * length 256, or anywhere if that is 0, 0. Only what is in sight. NULL if there
 * is none. */
struct Beast* beast_target(int x, int y, int dx, int dy, int range);

/* ---- Chains ---- */

/* A row of points that follow each other: tails, bodies of worms, ropes. */
#define CHAINS 24
#define LINKS 32
struct Chain {
  int used;
  int n;
  int x[LINKS];
  int y[LINKS];
  int px[LINKS];                     /* where it was, for chains that hang */
  int py[LINKS];
};
extern struct Chain* chains;         /* CHAINS */

/* A chain of n points, all at one place, or -1. */
int chain_new(int n, int x, int y);

/* The first point goes to (x, y), the others follow at a distance. */
void chain_follow(int chain, int x, int y, int distance);

/* The first point goes to (x, y), the others swing below it. */
void chain_hang(int chain, int x, int y, int distance, int gravity);

#endif
