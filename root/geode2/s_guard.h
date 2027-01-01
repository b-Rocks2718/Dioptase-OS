#ifndef S_GUARD_H
#define S_GUARD_H
#include "s_mob.h"

/* The guardians of the geodes, for the files that make them (s_guard_*.c). What they share is in
 * s_guard.c, and its head says how one adds a guardian. */

/* ---- the fight as a whole ---- */

#define ECLIPSE 8                    /* guard.heart for the one over the Edge, which has no heart to give */
#define GS_NONE 0                    /* nobody is awake */
#define GS_WAKES 1                   /* the heart has been touched: the hall shuts, it comes */
#define GS_FIGHTS 2
#define GS_FALLS 3                   /* it is beaten, and one watches it go */

struct Guard {
  int stage;                         /* GS_* */
  int time;                          /* ticks in it */
  int heart;                         /* HEART_*: which guardian */
  int X;                             /* the column of the heart in the world */
  int Z;
  int y;                             /* the first air over the floor */
  int high;                          /* the heart stands so much over that */
  int r;                             /* the radius of the ball, in blocks */
  /* All else in 16.16 blocks of the window. */
  int x;                             /* the middle of the hall */
  int z;
  int floor;                         /* what one stands on */
  int plane;                         /* so high the signs of its blows lie: the floor, or the water */
  int wide;                          /* so far from the middle the floor is free of crystals */
  int top;                           /* so high the hall is over its middle */
  int from_x;                        /* where its heart comes from when it has fallen: the guardian says so */
  int from_z;
  int life;
  int most;
  int least;                         /* it does not lose more than down to this in one phase */
  int phase;                         /* 1 .. 3: the guardian's own; it says when a new one begins */
  int phase_time;                    /* ticks in it */
  int struck;                        /* ticks since it was hurt */
  int away;                          /* ticks the player has been out of the hall */
  int taken;                         /* what it has lost since it has last opened */
};
extern struct Guard guard;

/* The time of a sign on this level: longer when it is calm, shorter when it is hard. */
int guard_ticks(int ticks);
/* It begins its next phase. */
void guard_phase(int phase);
/* So far a place is from the middle of the hall, and which way it lies. */
int guard_out(int x, int z);
int guard_way(int x, int z);
/* How far from a place to the player, level; and the angle. */
int guard_far(int x, int z);
int guard_angle(int x, int z);
/* For ticks in which nobody is to stand too close: the player drifts away from a place until they
 * are so far from it. */
void guard_makes_room(int x, int z, int far);
/* Nobody walks through it: the player is kept so far from a place at once. */
void guard_stands(int x, int z, int wide);
/* Bring a place back to at most so far from the middle. */
void guard_inside(int* x, int* z, int most);
/* From one angle towards another, at most so far. */
int guard_turn(int from, int to, int most);
/* From one number towards another, at most so far; and a part, 1 / 2^shift, of the way. */
int guard_near(int from, int to, int most);
/* The difference of two angles, -2048 .. 2047. */
int guard_between(int a, int b);
/* A number below n; and 1 in so many of 256 times. */
int guard_random(int n);

/* ---- where a blow falls ----
 *
 * Every blow is a zone: a piece of the hall, the ticks it is announced and the ticks it hurts. It
 * shows itself on the floor for as long as it is announced, and whoever is in it when it comes is
 * hit once. The guardian shows the blow itself; the zone is what is true. */

#define ZONE_DISC 1                  /* around (x, z), as wide as r */
#define ZONE_LANE 2                  /* from (x, z) along `yaw`, from `r0` to `r`, as wide to both sides as `half` */
#define ZONE_RING 3                  /* around (x, z): its rim is at r0 and runs outwards by `speed` to r */
#define ZONE_PIE 6                   /* a piece of the round floor: from r0 to r round (x, z), `half` angles to both sides of `yaw` */
#define ZONE_WALL 5                  /* across the whole hall, along `yaw`: its middle is at r0 from (x, z) and goes on by `speed` */
                                     /* to r; behind a stone nothing hurts one */
#define ZONE_SWEEP 4                 /* an arm of `half` to both sides out of (x, z), from r0 to r, that turns by `speed` */
struct Zone {
  short shape;                       /* ZONE_*, 0: a free place */
  short sign;                        /* ticks it is announced */
  short lasts;                       /* and ticks it hurts after that */
  short harm;
  int time;                          /* ticks since it was put there */
  int x;
  int z;
  int r0;
  int r;
  int half;
  int yaw;                           /* 4096 to the turn */
  int speed;
  int low;                           /* between these heights over the floor it hurts */
  int high;
  int push;
  short done;                        /* 1: it has hit, or somebody has slipped out from under it */
  short name;                        /* for tests: which blow of the guardian that is */
  short shown;                       /* 0: the guardian draws its sign itself */
  int plane;                         /* so high over the floor its sign lies, 0: where all of them do */
};
#define ZONES 24
extern struct Zone zones[ZONES];
/* A new one: harm and push, sign and lasting. Everything else is to be filled in: low is 0, high
 * two and a half blocks. Never NULL. */
struct Zone* zone_new(int shape, int name, int x, int z, int sign, int lasts, int harm, int push);
/* Ticks until this one hurts, 0 while it does. */
int zone_comes(struct Zone* z);
/* Is a place in it, a body `more` wide around that? For the rim of a ring and the arm of a sweep as
 * they will be so many ticks from now. */
int zone_holds(struct Zone* z, int x, int y, int zz, int more, int later);
void zones_clear(void);
/* Its place in zones[]. */
int zone_index(struct Zone* z);
/* A blow that is no zone hits the player: 1 it hurt, 2 they slipped out from under it, else 0. */
int guard_hits(int name, int harm, int from_x, int from_z, int push);

/* ---- its body ----
 *
 * What of it can be hit are creatures of the kinds MOB_PART + 0 .. 7, which do nothing by
 * themselves: the guardian puts each where it is in every tick. */

#define GUARD_PARTS 8
#define PART_SHUT 0                  /* a blow rings off */
#define PART_BARE 1                  /* it hurts */
#define PART_OPEN 2                  /* it hurts more */
#define PART_GONE 3                  /* there is nothing to hit */
struct Mob* guard_part(int which, int half, int height);
/* Put it there (the middle of its foot), and say what a blow does to it now. */
void part_at(int which, int x, int y, int z, int state);
struct Mob* part_mob(int which);
/* Has this opening given all that one can give, a seventh of its life? Then it is time to shut: from
 * now on what is open is only bare. */
int guard_full(void);
/* It has just been hit: ticks for which it is still white. */
int part_flash(int which);
/* What the crumbs that fly from it are made of, and how it sounds: SFX_*. */
void guard_flesh(int block, int sound);

/* ---- the hall ---- */

/* Put a block into the hall for the time of the fight. dx, dz from its middle, dy over the floor's
 * first air. What the hall is made of there, before the fight changed it. */
void hall_put(int dx, int dy, int dz, int type);
/* It is over, whichever way: the hall is what it was. */
void guard_ends(void);
int hall_get(int dx, int dy, int dz);
int hall_was(int dx, int dy, int dz);
/* The same for good, as part of what the hall is made of in this fight: no pick cuts it, and
 * whoever stands there is lifted. */
void hall_build(int dx, int dy, int dz, int type);
/* From now on what is empty in the hall under this height (dy) is water, 0: none; the guardian puts
 * the blocks itself, a layer at a time. Water runs by itself again when the fight is over. */
void hall_water(int dy);
/* Is there something solid at a place (16.16), one block over the floor? How far a jet comes from
 * a place along an angle, at most `most`. And does something stand close behind somebody at a
 * place, on the side from which a wave with this heading comes? */
int hall_solid(int x, int z);
int hall_reach(int x, int z, int yaw, int from, int most);
int hall_shelters(int x, int z, int yaw);
/* Is there somebody's body in the way of a block at this place? */
int hall_taken(int dx, int dy, int dz);
/* The light of the hall's crystals goes to a colour, 0xRRGGBB, with 0xFFFFFF as it always is, and
 * the air to another, so much of it, 0 .. 256. */
void hall_light(int rgb);
void hall_air(int rgb, int share);

/* ---- showing it ---- */

void guard_shake(int much);
/* A piece of light on the floor, a pose of one of the models MODEL_SIGN_*: for a sign that no zone
 * can draw by itself. */
void sign_draw(struct Frame* f, int model, int pose, int x, int z, int yaw);
/* Dust of a block at a place (16.16) on the floor. */
void guard_dust(int x, int z, int type, int count);
/* A model in the guardian's own light: guard_hue (HUE_*, or HUE_OWN) and so much of it. flash: 1 it
 * is white, for something small that has just been hit, 2 only as bright as can be. */
extern int guard_hue;
extern int guard_bright;
void guard_model(struct Frame* f, int model, int pose, int x, int y, int z, int yaw, int flash);
/* Music: a piece and its layers, from now on. */
void guard_music(int piece, int layers);

/* ---- for tests: tools/host/guards.h ---- */

/* The last blow that hit the player: its name, or -1. */
extern int guard_blame;
/* Where somebody would go now who knows this guardian well; 0: anywhere. How high they have to aim. */
struct Advice {
  int go;                            /* 1: to this place */
  int x;
  int z;
  int near;                          /* so near is good enough */
  int strike;                        /* 1: something that flies is to be struck back, there */
  int at_x;
  int at_y;
  int at_z;
  int keys;                          /* ADVICE_*: what else is to be done there, 0: nothing */
};
#define ADVICE_STRIKE 1
#define ADVICE_HEAVY 2               /* the blow that has been drawn back for long */
#define ADVICE_ROOT 4                /* the green heart, straight up */
#define ADVICE_UP 8                  /* climb */
#define ADVICE_GLIDE 16
#define ADVICE_BELL 32
#define ADVICE_USE 64
#define ADVICE_DASH 128              /* towards the light, through what is there */
#define ADVICE_RUN 256               /* straight at it, over what leads there */
void guard_advice(struct Advice* a);

/* ---- the guardians ---- */

void bells_wakes(void);
void bells_tick(void);
void bells_draw(struct Frame* f);
int bells_hit(int which, int harm, int how);
void bells_falls(void);
void bells_shift(int dx, int dz);
void bells_floor(int dx, int dz, int* type);
void bells_advice(struct Advice* a);

void kiln_wakes(void);
void kiln_tick(void);
void kiln_draw(struct Frame* f);
int kiln_hit(int which, int harm, int how);
void kiln_falls(void);
void kiln_shift(int dx, int dz);
void kiln_floor(int dx, int dz, int* type);
void kiln_advice(struct Advice* a);

void prism_wakes(void);
void prism_tick(void);
void prism_draw(struct Frame* f);
int prism_hit(int which, int harm, int how);
void prism_falls(void);
void prism_shift(int dx, int dz);
void prism_floor(int dx, int dz, int* type);
void prism_advice(struct Advice* a);

void umbra_wakes(void);
void umbra_tick(void);
void umbra_draw(struct Frame* f);
int umbra_hit(int which, int harm, int how);
void umbra_falls(void);
void umbra_shift(int dx, int dz);
void umbra_floor(int dx, int dz, int* type);
void umbra_advice(struct Advice* a);

void wyrm_wakes(void);
void wyrm_tick(void);
void wyrm_draw(struct Frame* f);
int wyrm_hit(int which, int harm, int how);
void wyrm_falls(void);
void wyrm_shift(int dx, int dz);
void wyrm_floor(int dx, int dz, int* type);
void wyrm_advice(struct Advice* a);

void gale_wakes(void);
void gale_tick(void);
void gale_draw(struct Frame* f);
int gale_hit(int which, int harm, int how);
void gale_falls(void);
void gale_shift(int dx, int dz);
void gale_floor(int dx, int dz, int* type);
void gale_advice(struct Advice* a);

void dynamo_wakes(void);
void dynamo_tick(void);
void dynamo_draw(struct Frame* f);
int dynamo_hit(int which, int harm, int how);
void dynamo_falls(void);
void dynamo_shift(int dx, int dz);
void dynamo_floor(int dx, int dz, int* type);
void dynamo_advice(struct Advice* a);

/* The Eclipse (s_guard_eclipse.c, s_end.c). */
void eclipse_wakes(void);
void eclipse_tick(void);
void eclipse_draw(struct Frame* f);
int eclipse_hit(int which, int harm, int how);
void eclipse_shift(int dx, int dz);
void eclipse_advice(struct Advice* a);
/* What its hall is made of in a column; what it shows over the picture; E: 1 if that was for it. */
void eclipse_column(int dx, int dz, int x, int z, unsigned char* col);
void eclipse_hud(struct Frame* f);
int eclipse_use(void);
/* So many of the lights that were won last go out; how many burn; and for tests what it is about. */
void eclipse_loses(int count);
int eclipse_count(void);
int eclipse_about(void);
void eclipse_wins(int count);

void root_wakes(void);
void root_tick(void);
void root_draw(struct Frame* f);
/* One of its parts is hit for so much: what it loses, -1: the blow rings off. */
int root_hit(int which, int harm, int how);
void root_falls(void);               /* a tick of its end; guard.time says how long it has been going on */
void root_shift(int dx, int dz);     /* 16.16 */
void root_floor(int dx, int dz, int* type);      /* what its floor is made of */
void root_advice(struct Advice* a);

#endif
