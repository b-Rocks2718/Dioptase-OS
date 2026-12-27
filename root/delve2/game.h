#ifndef GAME_H
#define GAME_H
#include "fx.h"
#include "region.h"
#include "draw.h"
#include "frame.h"
#include "clip.h"
#include "audio.h"
#include "input.h"
#include "things.h"

/* DELVE 2: what the parts of the game know of one another.
 *
 * Time goes in beats, 60 a second. In every beat the player's hand is read. In most of them
 * the world moves on by one tick, too; while a sign is being written only in every third
 * (game.c). Lengths are 16.16 metres, speeds 16.16 metres a tick, angles 65536 to the turn,
 * 0 east, a quarter north. Everything is integer arithmetic without any input but the
 * player's, so a game goes the same way every time. */

struct Beast;

extern int g_visiting;               /* an automated tour stays in the selected region */
extern int g_ticks;                  /* of the world */
extern int g_beats;
extern unsigned g_seed;              /* chance for what matters; what only glitters has its own */
extern int g_quake;                  /* ticks the ground still shakes */
extern int g_eye_right[3];           /* of the picture that is being put together, 2.14: for what */
extern int g_eye_up[3];              /* faces the eye */
extern struct PieceAt g_piece[PIECES_MAX];   /* where the pieces of the region are */
extern unsigned char g_style[STYLE_MAX];     /* how bright each switched light is, 0..16 */
extern unsigned char g_shut[256];    /* doors that are closed, by their number */

/* ---- What is remembered (save.c) ---- */

#define REGIONS 8
#define REGION_HOME 0
#define REGION_SHAFT 1
#define REGION_MINE 2
#define REGION_HALLS 3
#define REGION_SEA 4
#define REGION_WOOD 5
#define REGION_HOUSE 6
#define REGION_SMALL 7
#define THINGS_MAX 512

/* Persistent game progress, flags, region state words, and per-thing states written to save slots. */
struct Saved {
  int magic;
  int ticks;                         /* played */
  int region;
  int bed;                           /* number of the thing one wakes up at */
  int known;                         /* a bit for each pair of signs that has been met, by sign >> 1 */
  int flags;                         /* SAVED_* */
  int kind;                          /* a bit for each kind of creature one was good to, BEAST_* */
  int crystals;
  int deaths;
  int found;                         /* drawings, murals: a bit each */
  int scenes;                        /* silent scenes seen */
  int been;                          /* regions one has been to */
  int spare[20];
  int own[128];                      /* REGIONS * 16 words for the regions' own code */
  unsigned char thing[4096];         /* REGIONS * THINGS_MAX: state of each thing that keeps one */
};
extern struct Saved st;
#define SAVED_STAFF 1                /* one has the staff */
#define SAVED_RING 2                 /* two signs in one breath */
#define SAVED_DOG 4                  /* the good dog is a friend */
#define SAVED_WRITTEN 8              /* one has written a sign at least once */
#define SAVED_END 16                 /* one has seen the end */
#define SAVED_BACK 32                /* said something back, or written a sign from its other end */
#define SAVED_SEA 64                 /* the great one of the Sea is at rest */
#define SAVED_WOOD 128               /* and that of the Wood */

void save_new(void);
int save_read(void);                 /* 0, or -1 if there is none */
int save_exists(void);
void save_write(void);
/* The words of the region one is in. */
int* region_own(void);

/* ---- The player (player.c) ---- */

struct Player {
  struct Mover m;
  int px;                            /* where they were a tick ago, for the pictures in between */
  int py;
  int pz;
  int yaw;                           /* 65536 to the turn */
  int pitch;
  int eye;                           /* height of the eye over the foot, glides */
  int zone;
  int wet;                           /* 0 dry, 1 wades, 2 swims, 3 under water */
  int flames;                        /* of life, in quarters */
  int breath;                        /* in sixteenths */
  int rest;                          /* ticks since breath was last used */
  int crouch;
  int dash;                          /* ticks of a dash that are left */
  int dash_wait;
  int climb;                         /* ticks of pulling oneself up an edge that are left */
  int climb_from[3];
  int climb_to[3];
  int cling;                         /* 1: hangs on something that can be climbed */
  int drawn;                         /* ticks for which a ring draws them to itself */
  int drawn_to[3];
  int safe;                          /* ticks in which nothing hurts */
  int hurt;                          /* ticks since, counting down */
  int hurt_yaw;                      /* where it came from */
  int dead;                          /* ticks since they died, 0 alive */
  int held;                          /* somebody holds them: ticks left */
  int stride;                        /* metres walked, for the bob and the steps */
  int spark_wait;
  int air;                           /* ticks without ground */
  int want_jump;                     /* ticks for which a press of the key still counts */
  int over;                          /* 1: walks on the ceiling; change it by player_over */
  int roll;                          /* how far the picture has turned over, 0 .. half a turn */
  int lag;                           /* the eye's way behind a step, 16.16 m */
  int fell;                          /* how fast they last hit the ground */
  /* What signs have done to them: ticks left. */
  int glow;                          /* LIGHT */
  int unseen;                        /* DARK */
  int burning;                       /* FIRE: whoever touches them burns */
  int ice;                           /* COLD: takes one blow */
  int feather;                       /* RISE */
  int heavy;                         /* FALL */
  int swift;                         /* WAKE */
  int asleep;                        /* SLEEP */
  int sees;                          /* OPEN */
  int skip;                          /* AFTER: is not there */
  int mend;                          /* CLOSE: a wound closes */
};
extern struct Player pl;
#define EYE_HEIGHT 104858            /* 1.6 m */
#define EYE_CROUCHED 55705
#define PLAYER_RADIUS 77             /* units: 0.3 m */
#define PLAYER_HEIGHT 442            /* 1.73 m */
#define PLAYER_LOW 262               /* crouched: 1.02 m */
#define GRAVITY 338                  /* 16.16 m a tick for each tick: 18.6 m/s^2 */

int flames_most(void);               /* in quarters */
int breath_most(void);               /* in sixteenths */
/* Whoever has been put somewhere by hand: out of the ground if a foot is in it, and crouching
 * if there is no room to stand. A body that begins in a solid would go through it. */
void player_fit(void);
void player_place(int x, int y, int z, int yaw);
void player_tick(struct Input* in);
/* Hurt them by so many quarters of a flame, from a place; push: how far it throws them,
 * 16.16 m a tick. Returns 1 if it got through. */
int player_hurt(int quarters, int x, int y, int push);
/* The eye, and where it looks, 2.14. */
void player_eye(int* at);
/* Turn over: 1, the ceiling is the floor and they fall up to it; 0, as everybody. */
void player_over(int over);
/* 1, or -1 for whoever is turned over; the height of a place on their body so far (16.16 m)
 * from their feet; and of its lowest point. */
int player_up(void);
int player_z(int height);
int player_low(void);
void player_look(int* dir);
void player_draw(struct Frame* f);
/* They say SLEEP to themselves: beside a bed that is a journey (game.c). */
void player_sleeps(void);
/* They have lain in the bed of this number in this region. */
void bed_known(int number);
/* Whether anybody can see or hear them. */
int player_noticed(void);

/* ---- Signs (sign.c) ---- */

#define SIGN_NONE -1
/* Stroke sequence, breath cost, light RGB, and display colour (0x0BGR) of a sign in g_sign[]. */
struct SignKind {
  short strokes;
  char stroke[4];                    /* STROKE_* */
  short cost;                        /* breath, sixteenths */
  short r;                           /* light, 256 as painted */
  short g;
  short b;
  short colour;                      /* 0x0BGR, for strokes and glows */
};
extern struct SignKind g_sign[SIGN_COUNT];

/* What hangs on the staff, and what is being written. */
struct Staff {
  int writing;                       /* ticks since one began, 0 not */
  int count;                         /* strokes so far */
  char stroke[8];
  int age[8];                        /* beats since each was made */
  int loaded[2];                     /* signs, SIGN_NONE for none */
  int loaded_at;                     /* beat it was loaded */
  int sent;                          /* beats since something was sent, for the hand */
  int said;                          /* what it was */
  int how;                           /* SAY_* */
  int dust;                          /* beats since strokes fell to dust */
  int drag_x;                        /* the hand since the last stroke, mouse pixels */
  int drag_y;
  int breath_held;                   /* beats left in which the world goes slowly */
  int bare;                          /* 1: its crystal is gone */
};
extern struct Staff g_staff;
#define SAY_SEND 0
#define SAY_SELF 1
#define SAY_SET 2

/* One beat of writing. Returns 1 while the world should go slowly. */
int sign_beat(struct Input* in);
/* The sign that these strokes make, or SIGN_NONE. */
int sign_of(char* stroke, int count);
/* Whether the shape of a sign has been met; meeting it. */
int sign_known(int sign);
void sign_meet(int sign);
/* A great word that two signs make (GREAT_* of audio.h), or -1. */
int sign_great(int a, int b);
/* Draw a sign as light: its middle, the direction to its right (2.14) and up, half its size
 * in 16.16 m; shown: how much of it, 0..256 a stroke; colour 0x0BGR; over as in frame.h. */
void sign_draw(struct Frame* f, int sign, int* at, int* right, int* up, int size, int shown, int colour, int over);
/* What is being written, before the eye. */
void writing_draw(struct Frame* f);
/* The place of corner k (0 .. strokes) of a sign, in 1/256 of half its size, x right, y up. */
void sign_corner(int sign, int k, int* x, int* y);

/* ---- What signs do (act.c) ---- */

/* A sign has reached a place: a creature, a loose body, a thing or just the place. from: who
 * said it (BY_*). n: the face there, 2.14, all 0 in the air. */
#define BY_PLAYER 0
#define BY_BEAST 1
void act_at(int sign, int x, int y, int z, int* n, int zone, int by);
/* The player says it to themselves. */
void act_self(int sign);
/* It is written on a face near them. Returns 0 if there is none. */
int act_set(int sign, int sign2);
/* A great word at a place. */
void act_great(int great, int x, int y, int z, int zone);
/* Its figure of light (great.c). */
void great_begin(int kind, int x, int y, int z);
void greats_tick(void);
void greats_draw(struct Frame* f);
void greats_clear(void);
/* A stroke of light from a to b; the rest is as in struct Stroke. */
void stroke_light(struct Frame* f, int* a, int* b, int size, int colour, int over);
/* The creature that a sign has already been said to, so that act_at leaves it out. */
extern struct Beast* g_spared;
extern int g_stop;                   /* ticks for which time stands still for all but the player */
/* Whether a wall of light stands between two places. */
int runes_bar(int x0, int y0, int x1, int y1, int z);

/* What lies on the ground or hangs in the air for a while: fire, steam, a light that was left. */
struct Patch {
  short kind;                        /* PATCH_*, 0 free */
  short zone;
  int x;
  int y;
  int z;
  int reach;
  int left;
  int whole;
  int by;
};
#define PATCH_FIRE 1
#define PATCH_STEAM 2
#define PATCH_LIGHT 3
#define PATCH_SHADOW 4
#define PATCHES_MAX 20
extern struct Patch patches[PATCHES_MAX];
struct Patch* patch_new(int kind, int x, int y, int z, int zone, int reach, int ticks, int by);

/* Signs that have been set down. */
struct Rune {
  short sign;                        /* SIGN_NONE: free */
  short sign2;
  int x;
  int y;
  int z;
  int n[3];
  int right[3];
  int up[3];
  short zone;
  short wait;                        /* ticks until it works again */
  int left;                          /* ticks until it fades */
  short by;
};
#define RUNES_MAX 12
extern struct Rune runes[RUNES_MAX];
void runes_tick(void);
void runes_draw(struct Frame* f);
void runes_clear(void);
/* The glow that runs before one after HELLO. */
void trail_begin(void);
void trail_draw(struct Frame* f);

/* ---- What flies (shot.c) ---- */

struct Shot {
  short kind;                        /* SHOT_*, 0 free */
  short sign;
  short sign2;
  short by;                          /* BY_* */
  int x;
  int y;
  int z;
  int px;
  int py;
  int pz;
  int vx;
  int vy;
  int vz;
  short zone;
  short age;
  short life;
  short power;                       /* quarters of a flame, or blows */
  short owner;                       /* number of the creature it came from */
  short spare;
};
#define SHOT_SPARK 1                 /* the player's */
#define SHOT_SIGN 2                  /* a sign on its way */
#define SHOT_BOLT 3                  /* a creature's */
#define SHOT_WHEEL 4
#define SHOTS_MAX 48
extern struct Shot shots[SHOTS_MAX];
struct Shot* shot_new(int kind, int sign, int by, int* at, int* dir, int speed);
void shots_tick(void);
void shots_draw(struct Frame* f);
void shots_clear(void);

/* ---- Creatures (beast.c, b_*.c) ---- */

#define BEAST_NONE 0
#define BEAST_DOG 1
#define BEAST_PORRIDGE 2
#define BEAST_BIRD 3
#define BEAST_MOON 4
#define BEAST_FISH 5
#define BEAST_SOLDIER 6
#define BEAST_HORSE 7
#define BEAST_TREE 8
#define BEAST_GUEST 9
#define BEAST_GOWN 10
#define BEAST_ANSWERER 11
#define BEAST_BIGDOG 12
#define BEAST_PRECENTOR 13
#define BEAST_BIGFISH 14
#define BEAST_SUN 15
#define BEAST_MOTHER 16
#define BEAST_GOODDOG 17
#define BEAST_VERGER 18
#define BEAST_LAMPLIGHTER 19
#define BEAST_KINDS 20

/* What a creature is doing. Each kind has states of its own from MOOD_OWN on. */
#define MOOD_REST 0                  /* has not noticed anybody */
#define MOOD_LOOK 1                  /* has heard something, looks for it */
#define MOOD_HUNT 2
#define MOOD_WIND 3                  /* the pose before the blow */
#define MOOD_BLOW 4
#define MOOD_AFTER 5                 /* the blow is over: open for a moment */
#define MOOD_HURT 6
#define MOOD_WRITE 7
#define MOOD_CALM 8                  /* somebody was good to it: never again an enemy */
#define MOOD_DEAD 9
#define MOOD_ALLY 10                 /* woken from the dead, fights for the player */
#define MOOD_OWN 16

/* Runtime state of one creature: mover body, mood, animation cursor, status timers, and active sign writing. */
struct Beast {
  struct Mover m;
  short kind;                        /* BEAST_*, 0: free */
  short mood;
  int px;                            /* where it was a tick ago */
  int py;
  int pz;
  int yaw;
  short tip;
  short lean;
  short zone;
  short thing;                       /* number of its thing in the region, or -1 */
  int hp;
  int hp_most;
  int timer;                         /* ticks in this mood */
  int wait;                          /* ticks until it may strike again */
  short anim;                        /* movement of its figure */
  short anim_rate;                   /* 16: as made */
  int anim_at;                       /* 1/16 ticks since it began */
  int home_x;
  int home_y;
  int home_z;
  int seen_x;                        /* where it last knew the player to be */
  int seen_y;
  int seen_z;
  int seen_ago;                      /* ticks */
  int sees;                          /* 1: right now */
  short scale;                       /* 256 */
  short flash;                       /* ticks it still shows that it was struck */
  /* What signs have done to it: ticks left. */
  short frozen;
  short asleep;
  short bound;
  short lifted;
  short pinned;
  short blind;
  short opened;
  short aged;
  short burning;
  short stunned;
  short slowed;
  /* What it writes: a sign, stroke by stroke. */
  short sign;                        /* SIGN_NONE: nothing */
  short sign2;                       /* with the other hand */
  short written;                     /* ticks since it began */
  short stroke_time;                 /* ticks a stroke */
  short burst;                       /* ticks since it fell to pieces */
  int p[8];                          /* its own */
};
#define BEASTS_MAX 40
extern struct Beast beasts[BEASTS_MAX];
/* bcc knows no difference of pointers: which one of them is it? */
int beast_number(struct Beast* b);

/* What all of a kind have in common; the functions are called from beast.c by kind. */
struct BeastKind {
  short fig;
  short hp;
  short radius;                      /* units */
  short height;
  short step;
  short flies;                       /* 1: needs no ground */
  int speed;                         /* 16.16 m a tick */
  int sees;                          /* how far, 16.16 m */
  short heavy;                       /* 0 light .. 3 cannot be thrown or lifted */
  short great;                       /* one of the great ones */
};
extern struct BeastKind g_beast[BEAST_KINDS];

struct Beast* beast_new(int kind, int x, int y, int z, int yaw, int thing);
struct Beast* beast_find(int kind);
void beasts_tick(void);
void beasts_draw(struct Frame* f);
void beasts_clear(void);
/* Change what it does; begin a movement. */
void beast_mood(struct Beast* b, int mood);
void beast_anim(struct Beast* b, int anim, int rate);
int beast_anim_over(struct Beast* b);         /* a movement that does not repeat has ended */
int beast_event(struct Beast* b, int k);      /* its event k happens in this tick */
/* Helpers for their minds. */
int beast_far(struct Beast* b);               /* to the player, 16.16 m */
int beast_angle(struct Beast* b);             /* to the player: how much it would have to turn, -32768..32767 */
void beast_turn(struct Beast* b, int yaw, int most);
void beast_face(struct Beast* b, int most);   /* towards the player */
void beast_go(struct Beast* b, int x, int y, int z, int speed);   /* a step on the way there, round corners */
void beast_stop(struct Beast* b);
int beast_notices(struct Beast* b);           /* sees or hears the player now; remembers where */
/* A blow that reaches the player if they are within reach and before it. */
int beast_strikes(struct Beast* b, int reach, int half_angle, int quarters, int push);
/* A place of its body, in the world. */
void beast_spot(struct Beast* b, int tag, int* at, int* dir);
/* It is struck. from a place; blows. */
void beast_hurt(struct Beast* b, int blows, int x, int y, int z);
void beast_kill(struct Beast* b);
void beast_calm(struct Beast* b);             /* somebody was good to it */
/* It lies still as if dead or asleep from the start, and what it does when it is woken. */
int beast_awake(struct Beast* b);             /* free to think: not frozen, asleep, lifted ... */
/* A sign gets to it; returns 1 if it did something. */
int beast_sign(struct Beast* b, int sign, int by, int x, int y, int z);
int beast_great(struct Beast* b, int great, int x, int y, int z);
/* Begin to write. */
void beast_write(struct Beast* b, int sign, int stroke_time);
int beast_writing_over(struct Beast* b);
/* The creature nearest to a line of sight within a distance and angle, or NULL. */
struct Beast* beast_aimed(int* from, int* dir, int reach, int width);

/* The minds (minds.c sends each kind to its own file). When it is made; every tick while it is
 * awake and free, and when it is dead. */
void beast_begin(struct Beast* b);
void beast_think(struct Beast* b);
/* A kind's own answer to a sign: whether it did something; -1: as everybody. */
int beast_answers(struct Beast* b, int sign, int by);
/* How many of these blows get through. */
int beast_armour(struct Beast* b, int blows, int x, int y, int z);
/* Set by an armour that keeps a part of a blow for the next one: it takes no whole point of
 * strength yet, but it was felt, and that is to be seen. */
extern int g_hit_felt;
/* Its sign has been broken by its answer. */
void beast_silenced(struct Beast* b, int sign);
/* What else is drawn with it. */
void beast_adorn(struct Frame* f, struct Beast* b, int x, int y, int z);
/* One tick of its way. b->m.mind = MOVES_FREE: through everything. */
#define MOVES_FREE 99
void beast_moves(struct Beast* b);

/* Ways through the region (way.c): nodes of the net 0.75 m apart. */
void ways_region(void);
void ways_tick(void);
int way_node(int x, int y, int z);            /* the nearest place of the net, or -1 */
/* The next place on the way to the player, from there. Returns 0 if there is none. */
int way_to_player(int node, int* x, int* y, int* z);
/* The same to any place: worked out at once, for one goal at a time. */
int way_find(int from, int to);               /* length in steps, or -1 */
int way_step(int k, int* x, int* y, int* z);  /* place k on that way */

/* ---- Things (thing.c) ---- */

/* What a thing of the region is doing now. */
struct Item {
  int state;                         /* 0 as it was made; what else, says its kind */
  int timer;
  int piece;                         /* the piece of its name, or -1 */
  int piece2;                        /* the one named NAME_whole, or -1 */
  int light;                         /* the light of its name, or -1 */
  int level;                         /* 0..256: how far open, how bright */
  int beast;                         /* number of the creature that came from it, or -1 */
  int x;                             /* where it is now */
  int y;
  int z;
  int p[4];
};
extern struct Item items[THINGS_MAX];

void things_region(void);
void things_tick(void);
void things_draw(struct Frame* f);
/* Whether there is something to climb at a place; the direction out of the wall. */
int things_climb(int x, int y, int z, int* yaw);
/* A sign at a place: what stands there answers. Returns 1 if anything did. */
int things_sign(int sign, int x, int y, int z, int* n, int zone, int by);
int things_great(int great, int x, int y, int z);
/* A blow or a body at a place. */
void things_struck(int x, int y, int z, int power);
int thing_lifts(int piece);           /* whether a piece is the floor of a lift */
/* Whether what flies from here to there with fire in it is caught by something that burns away. */
int things_catch(int* from, int* to);
/* Whether a place, 16.16 m, is on the figure of a thing that signs (or a spark) can do something
 * with: what was aimed at a lamp or a chest ends there and does not fly on through it. */
int things_meet(int* at, int spark);
int figure_met(int fig, int x, int y, int z, int* at);
/* Everything of this name is told on or off. */
void tell_all(int name, int on);
int thing_of(int kind, int number);  /* the thing of this kind whose first parameter is number, or -1 */
int thing_named(char* name);
struct Thing* thing_at(int number);
void thing_state(int number, int state);      /* and remember it */
extern int g_progress;               /* tick at which the state of a thing changed last: one is getting on */
/* A piece moves: how far it is from home, units, and turned. */
void piece_shift(int piece, int x, int y, int z);
void piece_turn(int piece, int yaw);
void piece_show(int piece, int shown);

/* ---- Regions (realm.c, r_*.c) ---- */

/* Load it and stand at that thing; -1: at its start; -2 - n: at the bed of number n. 0, or -1. */
int realm_enter(int region, int thing);
void realm_begin(void);
void realm_tick(void);
void realm_draw(struct Frame* f);
int realm_sign(int sign, int x, int y, int z);
/* The player says a sign to themselves: 1 if it does something of its own here, instead of what
 * it does everywhere. */
int realm_self(int sign);
/* The darkness (r | g << 8 | b << 16) and the fog of the region change to these in so many ticks;
 * -1: to what the region has by itself. */
void realm_light(int dark, int fog, int ticks);
void realm_signal(int name, int on);
void realm_struck(int x, int y, int z);   /* a spark has hit something that is no creature */
int realm_meets(int* at);             /* the same as things_meet for what only this place has */
void realm_beast(struct Beast* b, int what);  /* BEAST_DIED, BEAST_CALMED, BEAST_NOTICED */
#define BEAST_DIED 1
#define BEAST_CALMED 2
#define BEAST_NOTICED 3
/* The sound of a step here: SFX_STEP_*. */
int realm_step(void);
int realm_fog(void);
int realm_dark(void);
/* The sign that the player stands before, for the hint; or -1. */
int realm_shown_sign(void);
extern int g_hint_sign;             /* a region's own answer to that, or -1 */
/* Whether a sign, or its opposite, stands before the player: carved, said by a face, or being
 * written by somebody. */
int realm_in_sight(int sign);
/* Where one should go now: what HELLO shows. Returns 0 if there is nothing. */
int realm_goal(int* x, int* y, int* z);
extern char* region_file[REGIONS];

/* ---- Silent scenes (scene.c) ---- */

int scene_begin(int number, int x, int y, int z, int yaw);
int scene_running(void);             /* its number, 0: none */
void scene_tick(void);
void scene_draw(struct Frame* f);

/* ---- Sparks (spark.c) ---- */

/* Small lights and dust that fly, fall and go out; they never matter. */
void spark_new(int x, int y, int z, int vx, int vy, int vz, int life, int size, int colour, int kind);
#define SPARK_LIGHT 0                /* added; falls slowly */
#define SPARK_DUST 1                 /* covers; falls */
#define SPARK_FLOAT 2                /* added; rises */
#define SPARK_STAY 3
void spark_burst(int x, int y, int z, int colour, int count, int speed, int size);
void dust_burst(int x, int y, int z, int colour, int count, int speed);
void ring_burst(int x, int y, int z, int colour, int size);       /* one ring that grows */
void sparks_tick(void);
void sparks_draw(struct Frame* f);
void sparks_clear(void);
/* A light in the world for this picture. */
void glim_add(struct Frame* f, int x, int y, int z, int radius, int r, int g, int b, int zone);
/* A light that flares up and goes out by itself. */
void flare(int x, int y, int z, int radius, int r, int g, int b, int ticks, int zone);
/* A colour times k sixteenths. */
int dimmed_colour(int colour, int k);
void glow_add(struct Frame* f, int x, int y, int z, int size, int colour, int kind, int over);
/* Fire as one sees it, on a round of ground: how wide it burns, how high, and in how many licks. */
void flames_draw(struct Frame* f, int x, int y, int z, int wide, int high, int licks, int seed);

/* ---- The course of things (game.c) ---- */

int game_new(void);
int game_go_on(void);
void game_beat(struct Input* in);
void game_draw(struct Frame* f);
/* Go to another region, to the thing of this number there. */
void game_travel(int region, int thing);
void game_die(void);
/* Everything goes dark, and one comes to in another region, at its first entry. */
void game_faint(int region);
/* The very end: dark, then the title. g_game_over is 1 as soon as that is to be shown. */
void game_ends(void);
extern int g_game_over;
/* What the picture fades to (0x0BGR) and how many beats a step takes (0: one): for the next
 * journey only. */
extern int g_fade_to;
extern int g_fade_slow;
/* Into the bottomless: a flame less, and back to where one last stood. */
void game_fall(void);
int game_fading(void);
/* A figure put into the picture. Returns it for changes, or NULL if there is no room. */
struct FigureDraw* draw_figure(struct Frame* f, int fig, int anim, int at, int x, int y, int z, int yaw, int zone);
/* How loud something is that happens at a place. */
void sound_at(int effect, int x, int y, int z, int loud);
void hum_at(int hum, int x, int y, int z, int loud);
void hums_clear(void);
/* Something that nobody wrote but the deep. */
void deep_says(int sign);

/* ---- Icons and words (hud.c) ---- */

void hud_icon(struct Frame* f, int icon, int x, int y, int fade);
void hud_light(struct Frame* f, int icon, int x, int y, int fade);      /* added to the picture */
void hud_box(struct Frame* f, int x, int y, int w, int h, int colour, int fade);
void hud_sheet(struct Frame* f, int down);     /* g_sheet, so many rows further down */
int hud_text(struct Frame* f, int x, int y, char* text, int fade);
int hud_width(char* text);
void hud_draw(struct Frame* f);
void hud_beat(struct Input* in);
/* A name comes up for a moment; NULL: none. */
void hud_title(char* text);
#define HINT_WRITE 0
#define HINT_SAY 1
#define HINT_JUMP 2
#define HINT_DASH 3
#define HINT_CROUCH 4
#define HINT_BOOK 5
#define HINT_WALK 6
#define HINT_SPARK 7
#define HINT_MAP 8
#define HINTS 9
void hud_hint(int hint);

#endif
