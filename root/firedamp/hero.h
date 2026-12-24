#ifndef FIREDAMP_HERO_H
#define FIREDAMP_HERO_H
#include "shade.h"

/* Wick, the salamander: how it moves and how it looks.
 *
 * Its chest is a point that holds on to any surface it touches and runs along
 * it, whichever way that points, or flies through the air in a leap. The rest of
 * the body follows the path the chest has taken, and the legs find footing by
 * themselves. */

/* What the player wants, once per tick. */
struct Pad {
  int x;                             /* -1, 0, 1 */
  int y;                             /* -1 up */
  int jump;                          /* pressed just now */
  int jump_held;
  int dash;                          /* pressed just now */
  int fire;                          /* held */
  int brace;                         /* held: stay where you are, the keys only aim */
  int aims;                          /* fire comes from a key: those that say where to go aim as well */
};

#define TRAIL 64                     /* points of the path remembered, a cell apart */
#define LEGS 4                       /* 0 near front, 1 near hind, 2 far front, 3 far hind */

/* A foot stands where it was put down until the body has gone too far from it. */
struct Leg {
  int x;                             /* foot */
  int y;
  int from_x;                        /* where a step began */
  int from_y;
  int step;                          /* ticks left of it, 0 standing */
};

#define HERO_FLIES 0
#define HERO_HOLDS 1
#define HERO_SWIMS 2

/* What it has done in this tick, for sounds and sparks: bits of `did`. */
#define DID_LEAP 1
#define DID_LAND 2
#define DID_DASH 4
#define DID_PUFF 8                   /* leapt in the air */
#define DID_STEP 16                  /* set down a foot */
#define DID_SPLASH 32                /* went into a liquid, or came out of it */
#define DID_DIG 64                   /* is going through loose ground: it has to be cleared around it */
#define DID_SLIP 128                 /* found no hold on a wall or under a ceiling that does not bear it */
#define DID_FAIL 256                 /* wanted to dash too soon, or once more in the air */
#define DID_BUMP 512                 /* can burrow, and dashed into what is too hard for that, with nothing soft beside it */
#define DID_CRUMB 1024               /* its chest is in a crumb of something firm: that has to be knocked away */
#define DID_CAUGHT 2048              /* it is shut in on all sides and tries to get out: what holds it has to break */

/* Wick, or any other salamander: an echo of him is one as well. Everything hero_tick
 * needs to know, and nothing about the keys. */
struct Hero {
  int x;                             /* chest */
  int y;
  int vx;                            /* per tick */
  int vy;
  int nx;                            /* the way its back points, length 256 */
  int ny;
  int mode;
  int run;                           /* speed along the surface, + is (-ny, nx) */
  int lean;                          /* ticks it has been leaning away from what it holds */
  int across;                        /* ticks it has run on although the keys do not point along the surface */
  int rounds;                        /* it is on its way over an edge, from below or along a wall, until it stands on top */
  int topped;                        /* ticks for which it still counts as having come from on top of something */
  int pushed;                        /* ticks it has been pushing against something under water */
  int rest;                          /* ticks it has not moved along the surface */
  int rest_nx;                       /* how the ground lay when it came to rest */
  int rest_ny;
  int idle;                          /* ticks at rest although the keys point along the surface */
  int halts;                         /* it has stopped on purpose, until the keys say something else */
  int downs;                         /* ticks at rest on something with nothing but down held, */
  int drops;                         /* and for how many it goes where that has sent it, over an edge close by, */
  int drop_x;                        /* which is in this column of cells */
  int came;                          /* which way it has moved last along the wall it holds on to: 1 down, -1 up */
  int sense;                         /* which way it is going along the surface, -1, 0, 1 */
  int facing;                        /* the same, but never 0: where the head is */
  int pad_x;                         /* the direction keys of the last tick */
  int pad_y;
  int ignore;                        /* ticks before it holds on to something again */
  int leapt_nx;                      /* back's direction when it leapt */
  int leapt_ny;
  int want_leap;                     /* ticks a press of the leap key is still good for */
  int may_leap;                      /* ticks after losing hold in which it can still leap */
  int dash;                          /* ticks left */
  int dash_rest;                     /* ticks until the next, */
  int want_dash;                     /* and for which a press of its key that came too soon is still good */
  int dash_x;
  int dash_y;
  int air_dash;                      /* dashes left before it touches something */
  int digs;                          /* ticks for which it still counts as digging: it is cleared ahead, so not every tick does */
  int look;                          /* angle of the head */
  int mouth;                         /* 0 shut .. 256 */
  int blink;                         /* ticks */
  int age;                           /* ticks */
  int hurt;                          /* ticks since a blow, downwards: it flashes */
  int flame;                         /* 0 .. 256: how strongly its fire burns */
  int hue;
  /* What it can do besides, set by the game. */
  int puffs;                         /* leaps in the air */
  int sails;                         /* glides when leap is held */
  int burrows;                       /* a dash goes through soft ground, not only through heaps of grains */
  int lift;                          /* percent added to a leap */
  int quick;                         /* percent added to its speed on walls and ceilings */
  int slow;                          /* percent taken off all speeds */
  /* And what became of it. */
  int did;                           /* DID_ bits of this tick */
  int hit;                           /* how fast it was when it landed */
  int puffs_left;
  int sailing;                       /* ticks since it began to glide */
  int updraft;                       /* fire is below: it rises */
  int wet;                           /* liquid around the chest, 0 .. 9 samples */
  int in;                            /* and which */
  int buried;                        /* ticks its chest has been inside something firm */
  int caught;                        /* ticks it has tried to get out of where there is no room for it, */
  int caught_x;                      /* and where that is, in cells */
  int caught_y;
  int aim;                           /* where the head points while aim_time lasts */
  int aim_time;
  int trail_at;                      /* newest point */
  int trail_x[TRAIL];
  int trail_y[TRAIL];
  int trail_nx[TRAIL];
  int trail_ny[TRAIL];
  struct Leg legs[LEGS];
  /* For others that look like it: their colours (skin.h). strips is NULL for Wick
   * himself; else it is the skin around the body, 8 rows of 8 colours, which must
   * stay as they are, like those of skin_slice. */
  unsigned char* strips;
  int body;                          /* first of 16: 8 of the skin from dark to light, eye, pupil, 6 of the throat */
  int fire;                          /* first of 8, from dull to white */
};

/* A stratum may have walls and ceilings that do not bear a salamander: if this
 * is set, it is asked before Wick takes hold of one or runs on along it, with
 * the place of its chest (1/256 cells) and the direction away from the surface
 * (length 256), and returns 1 if there is no hold. Ground is never asked about.
 * It is called for heroes that are only tried out, too, so it must change
 * nothing. Whoever enters a stratum clears it. */
extern int (*hero_slips)(int x, int y, int nx, int ny);

/* Put it down somewhere. */
void hero_place(struct Hero* h, int x, int y);

/* One tick of its life. */
void hero_tick(struct Hero* h, struct Pad* pad);

/* One tick of somebody who does not move by himself but is put where he is
 * wanted, with his back to (nx, ny): his body and his legs follow. Whether he
 * holds on to something (mode), which way he faces and where he looks is up to
 * the caller. */
void hero_follow(struct Hero* h, int x, int y, int nx, int ny);

/* Throw it off whatever it holds on to; for `ticks` it cannot hold on again. */
void hero_throw(struct Hero* h, int vx, int vy, int ticks);

/* What it had stopped before is gone, like a wall that gave it no hold and has melted: the keys that are held count as
 * newly pressed, and it goes on where they point. */
void hero_afresh(struct Hero* h);

/* Where its mouth is. */
void hero_mouth(struct Hero* h, int* x, int* y);

/* Write the orders to draw it into the scene. */
void hero_draw(struct Hero* h);

/* Make a copy that is upside down below a level y, as still water shows it, or
 * turned left to right about a line x, as a mirror does. It keeps the colours it
 * has. */
void hero_mirror_down(struct Hero* to, struct Hero* from, int y);
void hero_mirror_across(struct Hero* to, struct Hero* from, int x);

/* Set the creature colours that depend on the hue of its fire. */
void hero_dress(int hue);

/* A place on its spine, `back` cells behind the chest along the path. */
void hero_spine(struct Hero* h, int back, int* x, int* y, int* nx, int* ny);

#endif
