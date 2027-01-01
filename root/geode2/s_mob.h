#ifndef S_MOB_H
#define S_MOB_H
#include "game.h"
#include "sand.h"
#include "models.h"

/* The creatures of the sandbox, for the files that make them (s_mob*.c) and for the fight.
 *
 * All of them share one body: a place, a speed, health, and a state with the ticks spent in
 * it. What they have in common is in s_mob.c: walking on blocks, seeing, hunting, being hit,
 * reeling, dying. What a kind does besides is one function for its turn and, if a blow does
 * something special to it, one for being hit; both are chosen by the kind's number.
 *
 * The rule of every fight: SIGN, long enough to be seen and heard, then BLOW, then OPEN, when
 * it can be hit without danger. Whoever hits it in the last ticks of a sign makes it REEL. */

/* ---- kinds ---- */

#define MOB_GLOOMLING 1
#define MOB_CLODDER 2
#define MOB_SKITTER 3
#define MOB_THORNBACK 4
#define MOB_PUFFCAP 5
#define MOB_NIGHTWING 6
#define MOB_SPINDLE 7
#define MOB_GNAWER 8
/* Those of one land each (s_mob_land.c). */
#define MOB_STILL 9
#define MOB_LANTERNJAW 10
#define MOB_FURROW 11
#define MOB_SHARDBACK 12
#define MOB_ICEHORN 13
#define MOB_BOGMAW 14
/* Those of the Hollow (s_mob_deep.c). */
#define MOB_CINDERHOUND 15
#define MOB_SLAGGER 16
#define MOB_WISP_MOTHER 17
#define MOB_WISP 18
#define MOB_CHOIR 19
#define MOB_HOOKSAIL 20
#define MOB_ECHO 21
/* The peaceful ones (s_mob_beast.c). */
#define MOB_GRAZER 32
#define MOB_STRIDER 33
#define MOB_MOSSBACK 34
#define MOB_DEER 35
#define MOB_BIRD 36
#define MOB_FISH 37
/* What of a guardian can be hit (s_guard.h): eight kinds, the same in every fight. */
#define MOB_PART 24
#define MOB_KINDS 40                 /* 22, 23: room for those that come later */

#define MF_FLIES 1                   /* nothing pulls it down */
#define MF_LIGHT 2                   /* a blow sends it flying */
#define MF_NIGHT 4                   /* falls to dust in the light of day */
#define MF_PEACE 8                   /* does nobody any harm */
#define MF_CLIMBS 16                 /* walls are no obstacle */
#define MF_SWIMS 32                  /* lives in the water */

struct MobKind {
  short model;                       /* -1: it draws itself */
  short life;
  short harm;
  short sign;                        /* ticks its blow is announced, on NORMAL */
  int half;                          /* its body, 16.16 */
  int height;
  int speed;                         /* 16.16 blocks a tick */
  short turn;                        /* angles a tick */
  short push;                        /* so much of a push it feels, of 256 */
  short flags;                       /* MF_* */
  short voice;                       /* what it says when it notices one */
  short cry;                         /* and when it is hit */
};
extern struct MobKind mob_kinds[MOB_KINDS];

/* ---- states that all have; a kind's own begin at MS_OWN ---- */

#define MS_ROAM 0
#define MS_HUNT 1
#define MS_SIGN 2
#define MS_BLOW 3
#define MS_OPEN 4                    /* after its blow: now it can be hit */
#define MS_REEL 5                    /* hit in the last moment of its sign */
#define MS_DIES 6
#define MS_OWN 8

struct Mob {
  short kind;                        /* 0: a free place */
  short me;                          /* its place in mobs[] */
  short state;
  int time;                          /* ticks in it */
  int x;                             /* the middle between its feet */
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  int yaw;                           /* 4096 to the turn */
  int life;
  short sign;                        /* how long this sign lasts, or this daze */
  short ground;
  short wall;                        /* something stopped it in this tick */
  short stop;                        /* ticks it holds still because it has been hit */
  short flash;                       /* ticks it is white */
  short knock;                       /* ticks until it has its feet under it again */
  short slow;                        /* ticks of frost */
  short fire;                        /* ticks it burns */
  short hunts;                       /* it is after the player */
  short sees;                        /* them, just now */
  short lost;                        /* ticks since it has seen or heard them */
  short angry;                       /* it has been hit: it attacks in creative play, too */
  short waits;                       /* ticks it has waited for its turn to attack */
  short round;                       /* ticks it goes by the way round (mob_way) and not straight */
  short model;
  short pose;
  short bright;                      /* light of its own, 0 .. 255 */
  short dusk;                        /* ticks it has been in the light of day */
  int goal_x;                        /* where it goes, or what it aims at */
  int goal_y;
  int goal_z;
  int a;                             /* what the kind makes of them */
  int b;
  int c;
  int d;
};
#define MOBS 64
#define MOB_WHITE 5                  /* ticks somebody is white who has been hit */
extern struct Mob mobs[MOBS];
extern int mob_attackers;            /* how many are in a sign or a blow */
/* For tests: nobody comes by themselves. */
extern int mob_alone;

/* ---- s_mob.c, for the kinds ---- */

void mob_state(struct Mob* m, int state);
/* Begin to announce a blow, for as long as the kind and the level say. */
void mob_sign(struct Mob* m);
/* How far to the player, 16.16: level; and with the height. */
int mob_far(struct Mob* m);
int mob_far3(struct Mob* m);
/* The angle to a place. */
int mob_angle(struct Mob* m, int x, int z);
/* Turn towards an angle, at most so far. Returns what is left, 0 .. 2048. */
int mob_turn(struct Mob* m, int yaw, int most);
/* Gather speed along an angle; 0: come to rest. */
void mob_go(struct Mob* m, int yaw, int speed);
/* Walk to the player, straight or round what is in the way. */
void mob_toward(struct Mob* m, int speed);
/* Keep about so far from the player and go round them. */
void mob_circle(struct Mob* m, int far, int speed);
/* Stroll about. */
void mob_roam(struct Mob* m, int speed);
/* What flies keeps so high over the ground, and sways. */
void mob_hover(struct Mob* m, int high, int bob);
/* It is dazed for so many ticks. */
void mob_reel(struct Mob* m, int ticks);
/* Its body goes where its speed takes it. */
void mob_move(struct Mob* m);
/* Look for the player, or forget them. 1 while it is after them. */
int mob_minds(struct Mob* m);
/* Is it its turn to attack? Not when three do already, nor for a while from behind. */
int mob_may(struct Mob* m);
/* Could a blow that goes so high over the ground reach the player, or is there a wall between? */
int mob_reaches(struct Mob* m, int up);
/* Its blow reaches the player if they are so near (16.16, between the two bodies) and there is no wall
 * between: 1 it hurt, 2 they dodged, 0 neither. */
int mob_touch(struct Mob* m, int reach, int harm, int push);
/* Its body does not go through that of the player. */
void mob_beside(struct Mob* m);
/* It is hit: `yaw` is where the push goes. 1 if it was harmed. */
int mob_hurt(struct Mob* m, int harm, int yaw, int push, int how);
/* It catches fire. */
void mob_burn(struct Mob* m);
/* It leaves so many of an item, in so many of 256 times. */
void mob_leaves(struct Mob* m, int item, int least, int most, int chance);
/* It is gone, with a cloud of a colour. */
void mob_puff(struct Mob* m, int colour, int count);
void mob_free(struct Mob* m);
int mob_random(int n);
/* A place at random around another one, at most so far to every side: out[0..2]. (Three throws in
 * one call would fall otherwise with each compiler.) */
void mob_about(int x, int y, int z, int wide, int high, int* out);
/* A place the player is seen at from another one? */
int mob_clear_line(int x, int y, int z, int to_x, int to_y, int to_z);

/* ---- s_mob_way.c: the way to the player ---- */

/* One field for all: from every place near by the next step towards the player. */
void way_tick(void);
void way_forget(void);
void way_shift(int dx, int dz);
/* The middle of the next column on the way from a place: 1, or 0 if there is none. */
int way_next(int x, int y, int z, int* to_x, int* to_z);

/* ---- s_mob_come.c: who comes ---- */

void mob_come(void);
/* Those of one land each, by day as well as by night. */
void lands_come(void);
/* For tests of how fast it is: it is night, and so many of all kinds stand round the player. */
void mob_many(int n, int wait);
/* Has it lost its way so far off that it may go? */
int mob_goes(struct Mob* m);

/* ---- s_mob_nest.c: nests ---- */

void nests_tick(void);
void nests_clear(void);
/* One has just been broken. */
void nest_breaks(int x, int y, int z);

/* ---- s_mob_shot.c: what flies ---- */

#define SHOT_ARROW 1                 /* the four arrows */
#define SHOT_EMBER 2
#define SHOT_FROST 3
#define SHOT_LUMEN 4
#define SHOT_SPORE 5
#define SHOT_BOLT 6                  /* a spindle's light */
#define SHOT_WEB 8
#define SHOT_SHARD 9                 /* a spine of crystal, straight ahead */
#define SHOT_SLAG 10                 /* it goes on burning where it falls */
#define SHOT_BLOCK 7                 /* a clodder's head: `what` is the block */
void shot_new(int kind, int x, int y, int z, int vx, int vy, int vz, int harm, int mine, int what);
/* Speed (in v[0..2]) with which something thrown falls on a place after so many ticks. */
void shot_aim(int x, int y, int z, int to_x, int to_y, int to_z, int ticks, int* v);
/* The player strikes: what comes flying within reach goes back where they look. How many. */
int shot_strike(int yaw, int half, int reach);
/* Is it out of reach of everything, under the ground? */
int mob_hidden(struct Mob* m);
/* The nearest thing that comes flying at the player: its number, or -1; where it is in at[0..2]
 * and how fast in at[3..5]. */
int shot_coming(int* at);
/* A block that has come loose tumbles and falls to crumbs. */
void lump_new(int type, int x, int y, int z, int vx, int vy, int vz);
void shots_tick(void);
void shots_draw(struct Frame* f);
void shots_shift(int dx, int dz);
void shots_clear(void);

/* ---- drawing ---- */

void mob_model(struct Frame* f, int model, int pose, int x, int y, int z, int yaw, int hue, int bright);
void mob_cube(struct Frame* f, int type, int x, int y, int z, int yaw, int flash);
void mob_spot(struct Frame* f, int x, int y, int z, int size, int colour, int glow);

/* ---- the kinds' own ---- */

/* The turn of one, being hit (the harm that is left; -1: it rings off), dying (1: it is over),
 * and what is drawn besides its model. */
void skitter_turn(struct Mob* m);
int skitter_hit(struct Mob* m, int harm);
void gloomling_turn(struct Mob* m);
int gloomling_hit(struct Mob* m, int harm);
void gloomling_bursts(struct Mob* m);
void puffcap_turn(struct Mob* m);
int puffcap_hit(struct Mob* m, int harm, int how);
void nightwing_turn(struct Mob* m);
int nightwing_hit(struct Mob* m, int harm);
void spindle_turn(struct Mob* m);
int spindle_hit(struct Mob* m, int harm, int how);
void thornback_turn(struct Mob* m);
int thornback_hit(struct Mob* m, int harm, int yaw, int how);
void gnawer_turn(struct Mob* m);
void gnawer_below(struct Mob* m);      /* it begins under the ground */
int gnawer_hit(struct Mob* m, int harm);
void gnawer_draw(struct Frame* f, struct Mob* m);
void clodder_turn(struct Mob* m);
int clodder_hit(struct Mob* m, int harm, int yaw, int how);
void clodder_falls(struct Mob* m);
void clodder_draw(struct Frame* f, struct Mob* m, int x, int z);
void still_turn(struct Mob* m);
int still_hit(struct Mob* m, int harm, int how);
void lanternjaw_turn(struct Mob* m);
int lanternjaw_hit(struct Mob* m, int harm);
void furrow_turn(struct Mob* m);
void furrow_draw(struct Frame* f, struct Mob* m);
void shardback_turn(struct Mob* m);
int shardback_hit(struct Mob* m, int harm, int how);
void shardback_draw(struct Frame* f, struct Mob* m);
void icehorn_turn(struct Mob* m);
int icehorn_hit(struct Mob* m, int harm, int yaw, int how);
void icehorn_draw(struct Frame* f, struct Mob* m);
void bogmaw_turn(struct Mob* m);
int bogmaw_hit(struct Mob* m, int harm, int how);
void bogmaw_draw(struct Frame* f, struct Mob* m);
/* The ice an icehorn leaves behind it. */
void lands_tick(void);
void lands_draw(struct Frame* f);
void lands_clear(void);
void lands_shift(int dx, int dz);

void hound_turn(struct Mob* m);
int hound_hit(struct Mob* m, int harm, int how);
void slagger_turn(struct Mob* m);
int slagger_hit(struct Mob* m, int harm, int how);
void slagger_draw(struct Frame* f, struct Mob* m);
void mother_turn(struct Mob* m);
int mother_hit(struct Mob* m, int harm);
void mother_draw(struct Frame* f, struct Mob* m);
void wisp_draw(struct Frame* f, struct Mob* m);
void wisp_turn(struct Mob* m);
void choir_turn(struct Mob* m);
int choir_hit(struct Mob* m, int harm);
void choir_draw(struct Frame* f, struct Mob* m);
/* How far the ring of this verse has come, 0: there is none; and whether it runs at one's head. */
int choir_ring(int* high);
void hooksail_turn(struct Mob* m);
int hooksail_hit(struct Mob* m, int harm);
/* One can hold on to a hooksail: the one that is near enough, or -1; take hold; be carried, 0 when
 * that is over; let go. */
void sail_hangs(struct Mob* m);
int sail_near(void);
void sail_taken(struct Mob* m);
int sail_carries(struct Mob* m);
void sail_let_go(struct Mob* m);
void echo_turn(struct Mob* m);
int echo_hit(struct Mob* m, int harm);
void echo_draw(struct Frame* f, struct Mob* m);
/* The player has struck: an echo will remember it (s_fight.c). */
void echo_struck(void);
void echo_shift(int dx, int dz);
/* A slagger's ladle has come down there. */
void slag_lands(int x, int y, int z);
void deep_tick(void);
void deep_draw(struct Frame* f);
void deep_clear(void);
void deep_shift(int dx, int dz);

/* ---- s_mob_beast.c ---- */

void beast_kinds(void);              /* write their rows of mob_kinds */
void beast_turn(struct Mob* m);
int beast_hit(struct Mob* m, int harm);
void beast_leaves(struct Mob* m);
void beast_come(void);
void beasts_clear(void);
/* The tame striders, of which the world remembers two. */
void steeds_tick(struct Input* in);

/* A spindle's webs lie about for a while. */
void web_lands(int x, int y, int z);
void webs_tick(void);
void webs_clear(void);
void webs_shift(int dx, int dz);

/* ---- s_fight.c, for the creatures ---- */

/* A blow has hit: how long both hold still. */
void fight_stop(int ticks);
/* The player has slipped out from under a blow. */
void fight_slipped(void);

#endif
