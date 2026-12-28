#ifndef GAME_H
#define GAME_H
#include "geo.h"
#include "input.h"
#include "frame.h"
#include "worlds.h"
#include "audio.h"

/* The game: what is in the world besides blocks, what lives in the blocks, the player,
 * and what of all that is remembered. Everything here belongs to the main process
 * alone; it runs in ticks, 60 to the second. The same code runs on the development
 * machine under tools/host/play.c, without screen, sound and other processes. */

#define TICKS 60                     /* to the second */

/* ---- the state that is saved ---- */

#define BELT 9
#define STACK_MAX 99
#define LAMPS_MAX 32                 /* numbers of lamp posts in a world, from 1 */
#define PICKS 3
/* What is known of a world. */
struct WorldState {
  int seen;                          /* it has been entered */
  unsigned lamps;                    /* bit n: lamp post n burns */
  unsigned motes;                    /* bit n: mote n is taken */
  unsigned shards;                   /* bit n: shard n has been watched */
  int suns;                          /* bit r: the sun of region r shines; bit 0: the heart */
  int keepsake;                      /* 1: taken */
  int lamp;                          /* the one last touched, 0 for none: where one wakes */
  int flags;                         /* what a world remembers for itself */
};
/* A block that is not as the world file has it: x | z << 8 | y << 16 | type << 24 (y
 * needs seven bits, type eight). */
#define EDITS_MAX 49152
struct State {
  int magic;
  int bytes;
  int world;                         /* where the player is */
  int x;
  int y;
  int z;
  int yaw;                           /* 65536 to the turn */
  int pitch;
  int pick;                          /* 1..3; 0: bare hands */
  int gifts;                         /* GIFT_* */
  int ticks;                         /* played */
  int slot;                          /* of the belt, 0..8 */
  unsigned char kind[BELT];          /* blocks in the belt, 0 for an empty place */
  unsigned char count[BELT];
  short spare0;
  int deaths;                        /* times one's lamp has gone out */
  int ending;                        /* 0; 1, 2: which end has been reached (game_ending) */
  int free;                          /* 1 in free play mode, 0 in story */
  int free_seed;                     /* 0..999999 seed of the free-play island */
  int free_time;                     /* ticks into the 12-minute free-play day */
  unsigned book_have;                /* bit 0..14: scene seen to end; 15, 16: endings 1, 2 */
  unsigned book_seen;                /* bit 0..16: page looked at in the book */
  unsigned hints;                    /* bit for each hint (HINT_*) that need not be shown again */
  int spare;
  struct WorldState worlds[16];      /* WORLD_COUNT are in use */
};
#define GIFT_BREATH 1                /* the lamp does not fade under water */
#define GIFT_KITE 2                  /* gliding */
#define GIFT_BELL 4                  /* one's own bell */
#define GIFT_WARMTH 8                /* the lamp reaches further */
#define GIFT_BLANKET 16              /* the lamp comes back by itself, slowly */
extern struct State st;
#define HERE (&st.worlds[st.world])

/* ---- changing blocks: edit.c ---- */

/* Make a block another one: the world, its light, whatever lives there and the list of
 * what has changed follow. */
void set_block(int x, int y, int z, int type);
/* The same for a block that comes and goes by itself (roots, flowing water): it is not
 * remembered. */
void set_passing(int x, int y, int z, int type);
/* Many blocks at once: between begin and end light is not worked out. */
void edit_begin(void);
void edit_end(void);
/* The same for the runs of one column, between edit_column(1) and edit_column(0): nothing but
 * this column may change then. */
void edit_column(int on);
/* What has changed in the world that is loaded, as a list for the file, and back. */
extern int g_edit_count;
extern int g_edit_floats;            /* has a float or a helm been put anywhere here? */
unsigned* edit_list(void);
/* Has the block at a place been changed by somebody since the world was made? */
int edit_made(int x, int y, int z);
/* While a world is being made, before its light: a block that counts as put by somebody. */
void edit_place(int x, int y, int z, int type);
void edit_clear(void);
void edit_apply(void);

/* ---- living blocks: sim.c ---- */

void sim_clear(void);
/* After a world has been loaded: find what lives in it. */
void sim_find(void);
/* A block has changed from `before` to what it is now. */
void sim_changed(int x, int y, int z, int before);
void sim_tick(void);
/* Plant a seed that points along dir (0 +x, 1 -x, 2 +z, 3 -z, 4 up, 5 down). */
void sim_seed(int x, int y, int z, int dir);
/* A fresh pod in a pot or a tray, if the place is empty: never round a foot, and what a
 * player has put there stays. */
void sim_pod(int x, int y, int z, int dir);
extern int dir_x[6];
extern int dir_y[6];
extern int dir_z[6];
#define DIR_UP 4
/* The light at a place, 0..255: of the world, and of the player's lamp. */
int light_here(int x, int y, int z);
/* The seeds that somebody has planted and where they point, for the file: a word each,
 * the count returned; and back, before sim_find. */
int sim_seeds_out(unsigned* out, int most);
void sim_seeds_in(unsigned* in, int count);
/* A dimling eats the light of the glowcap there. */
void sim_eat(int x, int y, int z);

/* Water that runs: water.c. How strong it runs in a cell, 1..8, or 0. */
int water_runs(int x, int y, int z);
/* Somebody puts a block there: if water ran in the cell, 1, and that is over. */
int water_put(int x, int y, int z);
void water_clear(void);
void water_changed(int x, int y, int z);
void water_tick(void);
/* Let it run until it has come to rest; and is it at rest? */
void water_settle(void);
int water_rests(void);
int water_count(void);               /* cells in which water runs */

/* Current: circuit.c. */
void circuit_clear(void);
void circuit_changed(int x, int y, int z, int type);
void circuit_tick(void);
/* Turn the switch, or strike the bell, at a place: 1 if there is one. */
int circuit_toggle(int x, int y, int z);
/* Is there something at a place that answers when it is touched: a switch, a bell, a wheel? */
int circuit_touched(int x, int y, int z);
/* Where the next mover, drill or fan that is put looks (dir_*); and one that stands. */
void circuit_look(int dir);
void circuit_dir(int x, int y, int z, int dir);
/* What the fans do to somebody at a place: added to the three pushes. */
void circuit_wind(int x, int y, int z, int* push_x, int* push_y, int* push_z);

/* Embers, fire, charges, bells: heat.c. */
void heat_clear(void);
void heat_changed(int x, int y, int z, int type);
void heat_tick(void);
/* The speed upwards that steam gives at a place, or 0. */
int steam_lift(int x, int y, int z);
void blast_light(int x, int y, int z);
void bell_ring(int x, int y, int z);

/* The endless world of the sandbox comes and goes in tiles (win.h). NAME_tile_in: the tile
 * that begins at window (x0, z0) has come up; NAME_tile_out: it is about to go. NAME_shift:
 * the window moves, and every place that is remembered becomes so many blocks less. */
void sim_tile_in(int slot, int x0, int z0);
void sim_tile_out(int x0, int z0);
void sim_shift(int dx, int dz);
void water_tile_in(int x0, int z0);
/* All water that runs in the columns [x0, x1] x [z0, z1] looks whether it still can. */
void water_again(int x0, int z0, int x1, int z1);
void water_tile_out(int x0, int z0);
void water_shift(int dx, int dz);
void circuit_tile_part(int x, int y, int z, int type);
void circuit_tile_out(int x0, int z0);
void circuit_shift(int dx, int dz);
void heat_tile_out(int x0, int z0);
void heat_shift(int dx, int dz);
void player_shift(int dx, int dz);
void things_shift(int dx, int dz);
void life_shift(int dx, int dz);
void sparks_shift(int dx, int dz);
void rings_shift(int dx, int dz);

/* ---- the player: player.c ---- */

struct Player {
  int x;                             /* the middle between the feet */
  int y;
  int z;
  int vx;                            /* 16.16 blocks a tick */
  int vy;
  int vz;
  int yaw;                           /* 65536 to the turn, 0 along +x, a quarter along +z */
  int pitch;
  int ground;                        /* stands on something */
  int wet;                           /* 0 dry, 1 in water, 2 the eye is under */
  int climbing;
  int eye;                           /* height of the eye over the feet; it follows steps slowly */
  int lamp;                          /* radius of the lamp, 16.16 blocks: health */
  int hurt;                          /* ticks since the last blow, for the picture */
  int safe;                          /* ticks until the next one can come */
  int stride;                        /* way since the last step was heard */
  int dig_x;                         /* the block being dug */
  int dig_y;
  int dig_z;
  int dig;                           /* how far, 0..DIG_DONE */
  int swing;                         /* ticks into the swing of the pick, 0 at rest */
  int wait;                          /* ticks until the next block can be put */
  int refused;                       /* ticks to show that one could not be put there */
  int burnt;                         /* ticks in which light does not mend the lamp */
  int hoist;                         /* ticks left to pull oneself out of the water */
  int perch;                         /* ticks left in which one stays on the end of what one has climbed */
  int soft;                          /* ticks left in which one treads softly and does not leave an edge */
  int air;                           /* ticks in the air */
  int glide;
  /* What is aimed at. */
  int aim;                           /* 0 nothing, 1 a block, 2 a block that the pick does not cut */
  int aim_x;
  int aim_y;
  int aim_z;
  int aim_face;                      /* the side of it: the direction it looks to, 0..5 */
  int aim_near;                      /* how far from the eye, 16.16 */
  int aim_body;                      /* the body (body.h) it belongs to, or -1 */
  int edge;                          /* 1: nothing is aimed at, but one looks down over the edge one stands on
                                      * with a block in the hand: aim_* is that edge, and the block goes before it */
  int on_body;                       /* the one the player stands on, or -1 */
  int ride;                          /* the one last stood on; in the air over it one keeps its pace */
  int ride_left;                     /* for so many ticks */
  int helm;                          /* the one whose helm is within reach, or -1 */
  int steers;                        /* 1: they hold it: the keys move the ship */
  int lost;                          /* ticks since the lamp went out, or 0 */
  int flying;                        /* 1: flying freely in free play */
};
#define DIG_DONE 4096
#define LAMP_FULL 786432             /* 12 blocks */
#define LAMP_MORE 32768              /* half a block, for every eighth mote that has been found */
#define LAMP_WARM 983040             /* 15, with GIFT_WARMTH */
#define EYE_HEIGHT 106168            /* 1.62 */
#define BODY_HALF 19660              /* 0.3 */
#define BODY_HEIGHT 117965           /* 1.8 */
#define REACH 5
extern struct Player pl;
/* The radius of the lamp when nothing is wrong. */
int lamp_full(void);
/* How many motes have been found in all worlds together. */
int motes_found(void);
/* Put the player somewhere, at rest. */
void player_place(int x, int y, int z, int yaw);
void player_tick(struct Input* in);
/* Its two halves, for the sandbox, which has hands of its own: moving, 0 if the player's
 * light is out; and finding what is aimed at. */
int player_move(struct Input* in);
void player_aim(void);
/* Is what one looks at a block that the key for using takes or moves? */
int player_touches(void);
/* Where a seed in the hand would shoot to. */
void player_draw(struct Frame* f);
/* The lamp shrinks by a radius; from is where the blow came from, for the push; strong
 * is the push, 16.16 blocks a tick. */
void player_hurt(int radius, int from_x, int from_z, int strong);
/* So many crumbs of a kind of block fly up from a place in blocks. */
void dust(int x, int y, int z, int type, int count);
/* Whether a box of a body's size at a place is free of solid blocks. */
int body_fits(int x, int y, int z, int half, int height);
/* Follow a ray from a place through blocks: 1 if it hits one within `far` blocks, whose
 * place and side then are in ray_*. */
int ray_cast(int x, int y, int z, int dx, int dy, int dz, int far, int water);
extern int ray_x;
extern int ray_y;
extern int ray_z;
extern int ray_face;
extern int ray_dist;                 /* 16.16 */
/* Put blocks into the belt: 1 if there was room. Take one of the chosen place. */
int belt_add(int type, int count);
int belt_has(int type);
/* The unit vector the player looks along, 16.16. */
extern int look_x;
extern int look_y;
extern int look_z;

/* ---- things: thing.c ---- */

/* What is in the world and is not a block. */
#define THING_LAMP 1                 /* a lamp post */
#define THING_SUN 2
#define THING_HEART 3
#define THING_SHARD 4
#define THING_MOTE 5
#define THING_KEEPSAKE 6
#define THING_EXIT 7
#define EXIT_OPEN 0                  /* its states */
#define EXIT_SHUT 1                  /* a world's own code has shut it */
#define EXIT_LEFT 2                  /* the player has to step out of it before it takes them */
#define THING_FLOWER 8
#define THING_PROP 9
#define THING_SIGNAL 10
#define THING_SPAWNER 11
#define THING_DIMLING 20
#define THING_GNAWER 21
#define THING_QUEEN 22
#define THING_FIGURE 23              /* one of the eight, in a scene */
#define THING_ANIMAL 24
#define THING_CLERK 25
#define THING_STILL 26               /* a figure of stone that moves when nobody sees it */
#define THING_EEL 27
#define THING_FOREMAN 28
#define THING_LISTENER 29
struct Thing {
  short kind;                        /* 0: a free place */
  short state;
  int timer;                         /* ticks in this state */
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  short yaw;                         /* 4096 to the turn */
  short model;                       /* -1: none */
  short pose;
  short number;                      /* p[0] of its mark */
  struct Mark* mark;                 /* where it comes from, or NULL */
  int a;                             /* what the kind makes of them */
  int b;
  int c;
  int d;
};
#define THINGS_MAX 256
extern struct Thing things[THINGS_MAX];
extern int thing_count;              /* places used */
void things_clear(void);
/* After a world has been loaded: what its marks say. */
void things_from_marks(void);
struct Thing* thing_new(int kind, int x, int y, int z);
/* The thing of a kind with this number, or NULL. */
struct Thing* thing_find(int kind, int number);
/* Does a block belong to the heart of this world, which still sleeps? */
int heart_of(int x, int y, int z);
/* Somebody strikes at a place, or asks there: a sun that sleeps within reach (16.16) answers
 * with lights that fly to what it waits for. */
void sun_ask(int x, int y, int z, int reach);
/* A sun that sleeps cannot be dug out: its crystals only ring, and it answers. Several people
 * have spent an evening on freeing a star that waited for something quite different. */
int sun_guards(int x, int y, int z);
/* A bright drop falls every two seconds from a height on what stands below, or on a floor
 * that is no block (0: none). It loses itself where there is nothing for a long way. */
#define DROP_PACE 130                /* ticks from one drop to the next; places with other numbers have them at other times */
void light_drips(int x, int top, int z, int floor, int number);
/* The same with a colour of its own: something of this colour is missing there. With a trail
 * that lasts so many ticks it is seen through a very large room; 0: none. Returns the height
 * of the ground when a drop lands, else 0. */
int colour_drips(int x, int top, int z, int floor, int number, int colour, int trail);
/* The same in the Hush: a sun drips in the colour of its note, sounds it softly below,
 * and a small ring of light shows the place. Half of the drops fall so far beside it,
 * if that is not 0. */
void note_drips(struct Thing* sun, int pitch, int aside);
/* The colour of the bell that a sun of the Hush waits for (w_hush.c). */
int hush_colour(int sun);
/* So many pearls over a bell, as in the round hall of the Hush: its place in the melody. */
struct Frame;
void pearls_draw(struct Frame* f, int x, int y, int z, int tx, int tz, int count, int size, int colour, int glow);
/* The player strikes: 1 if it was the great listener. */
int hush_struck(void);
/* Does an old ladder lean where somebody with the feet at this height can climb it?
 * 2 on its topmost rung, where it does not go on. */
int thing_climbed(int x, int y, int z);
void things_tick(void);
/* What the keepsake of a world looks like: a model. */
int keepsake_model(int world);
/* The mark of a kind with this number (p[0]), or NULL. */
struct Mark* mark_find(int kind, int number);
/* What the player can use right now: the thing, or NULL. */
extern struct Thing* thing_near;
void thing_use(struct Thing* t);
/* The player strikes: whatever is close before them. 1 if that hit something. */
int things_struck(void);
/* Add what is to be seen to the frame. */
void things_draw(struct Frame* f);
/* Something makes noise at a place: 0..255. */
void noise(int x, int y, int z, int loud);

/* ---- rings of light: rings.c ---- */

/* From now on nothing shines in this world but what sounds; or everything as usual (then
 * air_world has to be called). */
void rings_dark(int dark);
int rings_only(void);
/* The player makes a sound that shows so many blocks around them; a bell in a block. */
void ring_here(int reach);
void ring_from(int x, int y, int z);
/* A soft sound at a block. */
void ring_small(int x, int y, int z);
/* The same from the great listener, in its own colour: one sees behind which pillar it is. */
void ring_rose(int x, int y, int z);
/* How bright a ring is at a place now, 0..255. */
int ring_light(int x, int y, int z);
void rings_tick(void);

/* Small lights and dust: spark.c. */
#define GRAVITY_DUST 160
void spark(int x, int y, int z, int vx, int vy, int vz, int colour, int life, int glow);
void spark_burst(int x, int y, int z, int colour, int count, int speed, int glow);
/* A round piece of light that hangs in the air and fades, the larger the longer it lasts. */
void spark_trace(int x, int y, int z, int colour, int life);
/* A light that flies from one place to another in so many ticks. */
void spark_fly(int x, int y, int z, int to_x, int to_y, int to_z, int colour, int ticks);
/* The same, large, with a long tail: from one sun to another. */
void spark_call(int x, int y, int z, int to_x, int to_y, int to_z, int colour);
/* A repeat of the same call, visible but with no landing chord. */
void spark_reminder(int x, int y, int z, int to_x, int to_y, int to_z, int colour);
/* A star that falls out of the sky, with a trace in its colour that hangs there for a while. */
void spark_star(int x, int y, int z, int to_x, int to_y, int to_z, int colour);
/* Where the great light or the star is that is on its way, and where to; 0: there is none. */
int spark_calling(int* at, int* to);
void sparks_tick(void);
void sparks_draw(struct Frame* f);
void sparks_clear(void);

/* ---- silent scenes: scene.c ---- */
void scene_begin(struct Thing* shard);
int scene_running(void);
void scene_tick(struct Input* in);
/* The camera and the figures of the scene. */
void scene_draw(struct Frame* f);

/* ---- a world as a whole: realm.c ---- */

/* Load a world, light it and make everything in it as it is remembered; put the player
 * at a mark: `entry` MARK_LAMP with the lamp's number, MARK_EXIT with the world one
 * comes from, MARK_START. 0, or -1. */
int realm_enter(int world, int entry, int number);
/* The time the parts of that have taken, in jiffies: file and changes, columns, colours,
 * things, water, light, the day. */
#define REALM_PARTS 7
extern int realm_took[REALM_PARTS];
void realm_tick(void);
/* A lamp post is touched; the sun of a region wakes; the heart. */
void realm_lamp(struct Thing* lamp);
void realm_point(struct Thing* lamp, int count);     /* sparks to the next dark ones */
void realm_sun(int region);
void realm_heart(void);
/* How far a region is awake, 0..256. */
int realm_awake(int region);
/* The light of the island goes to this much, 0..256, by and by. */
void realm_day_to(int day);
/* What the wind does to somebody at a place: added to the three pushes. */
void realm_wind(int x, int y, int z, int* push_x, int* push_y, int* push_z);
/* 0 the region is asleep .. 256 full day at a place. */
int day_at(int x, int z);
void realm_draw(struct Frame* f);    /* the small plants */
/* Something wants to be told apart by the world's own code: w_*.c. */
/* The world has been read and nothing has been made of it yet, neither light nor things:
 * what is otherwise than in its file is put straight into VOX. */
void world_prepare(void);
void world_sun(int region);         /* a new sun bit is set, before the save */
/* The voices of the island's music. */
int island_layers(void);
/* E where nothing is to be touched: does something on the island answer? */
int island_call(void);
/* The signs of the sky as a compass, for a frame (w_island.c). */
void island_compass(struct Frame* f);
void world_begin(void);              /* the world has been loaded */
void world_tick(void);
void world_draw(struct Frame* f);
void world_root(int x, int y, int z);    /* a root has grown to there */
/* Does a root out of this place go on growing for as long as there is something to reach? */
int world_root_longs(int x, int y, int z);
void world_water(int x, int y, int z);   /* water has run to there */
void world_current(int x, int y, int z); /* a wire there has got current */
/* Somebody has fallen: does something of this world catch them before they wake at their
 * lamp? Then 1, with the place and the heading (ANGLE_*). */
int world_catches(int* x, int* y, int* z, int* yaw);
void world_bell(int pitch, int x, int y, int z);
void world_body(int which);              /* a body (body.h) has its turn */
void world_lamp(struct Thing* lamp);     /* a lamp post has caught */
void world_heart(void);                  /* the player touches the heart */
void world_use(struct Thing* t);         /* E at a signal whose d is 1 */
void world_noise(int x, int y, int z, int loud);     /* something makes noise */
void world_call(void);                   /* E where there is nothing to use: the player claps */

/* ---- the course of the game: game.c ---- */

extern int g_ticks;                  /* since the program began */
extern unsigned g_seed;
/* An effect at a place, as loud as it is there. */
void sound_at(int effect, int x, int y, int z, int loud);
/* Go to another world: the picture fades, and there one is. */
void game_travel(int world, int entry, int number);
/* Fade out, put the player elsewhere in this world, fade in. */
void game_move(int x, int y, int z, int yaw);
/* At a burning lamp: choose another to go to. */
void game_lamps(void);
/* 1 while they look, 2 while they look at one of them. */
int game_choosing(void);
/* Something has been given: its icon, large, after so many ticks. */
void game_gift(int icon, int wait);
/* The end of the game: 1 the ninth lamp is lit, 2 the way out has been dug (ending.c). */
void game_ending(int which);
void ending_begin(int which);
int ending_running(void);
void ending_tick(struct Input* in);
void ending_draw(struct Frame* f);
void island_sky_all(void);
void island_sun_day(void);
/* ---- picture book and home delights: book.c, w_home.c ---- */
int book_open(void);
void book_open_ui(void);
void book_close(void);
void book_tick(struct Input* in);
void book_draw(struct Frame* f);
void book_unlock_scene(int world, int shard_num);
void book_unlock_ending(int which);
int book_has_new(void);
int book_stirring(void);
void book_home_enter(void);
void book_home_tick(void);
void home_begin(void);
void home_tick(void);
void home_draw(struct Frame* f);
void home_use(struct Thing* t);
void boat_begin(void);
void boat_tick(void);
void boat_draw(struct Frame* f);
void boat_use(struct Thing* t);
/* Does the player sit at the oars? */
int boat_rows(void);
int home_spy_open(void);
void home_spy_tick(struct Input* in);
void home_spy_draw(struct Frame* f);
/* The name of a place, large, for some seconds. */
void game_title(char* text);
extern int g_quake;                  /* the picture trembles, 0..255 */

/* The whole program on this machine; and one tick, for the host. */
void game_run(void);
extern int game_rate;                /* 1: show how many pictures a second there are */
void game_visit(int only);           /* measure that everywhere, or in one world */
void game_end(int which);            /* for tests: one of the two ends, at once */
/* For tests: a creative world of this seed, at a place of it unless that is 0, 0. */
void game_sand(int seed, int X, int Z, int foes);
/* For tests: s_wander.c with workers and pictures. How many windows were wrong, or -1. */
int game_wander(int shifts, int seed);
/* Run about there, and count how many pictures were late: stroll in s_wander.c. */
void game_stroll(int seed, int X, int Z, int* out);
void game_tick(struct Input* in);
void game_draw(struct Frame* f);
/* Where the player looks from, the lamp and the sky, for a frame that is empty so far. */
void game_camera(struct Frame* f);
/* A new game; `loaded` says that the island of one stands there already, untouched. */
int game_new(int loaded);
/* Begin once more at the start of the world that is loaded. */
void realm_start(void);

/* ---- hud.c ---- */
void hud_draw(struct Frame* f);
void hud_tick(struct Input* in);
/* Letters: the capitals of the eight. Returns the width. */
int hud_text(struct Frame* f, int x, int y, char* text, int fade);
int hud_width(char* text);
void hud_box(struct Frame* f, int x, int y, int w, int h, int colour, int fade);
/* The picture is darker in a rectangle: `left` eighths of it are left. */
void hud_dim(struct Frame* f, int x, int y, int w, int h, int left);
void hud_icon(struct Frame* f, int icon, int x, int y, int fade);
/* One of the few hints: keys as pictures. */
void hud_hint(int which);
/* The player has been put somewhere else: hints that belong to a place go. */
void hud_elsewhere(void);
/* What was in a place of the belt falls out of it, or, with BELT, what found no room. */
void hud_fell(int slot, int kind);
/* A mote has been found: the stars round the lantern show how many that makes. */
void hud_mote(void);
/* The keepsake of a world has been taken: show the shelf in the house for a moment. */
void hud_keepsake(int world);
/* The lantern as it hangs at the left, and its stars, for the pause. */
void hud_lantern(struct Frame* f);
#define HINT_WALK 1
#define HINT_JUMP 2
#define HINT_USE 3
#define HINT_DIG 4
#define HINT_PUT 5
#define HINT_BELT 6
/* 7 is the book's (book_data.h) */
#define HINT_CAREFUL 8
#define HINT_CLIMB 9
#define HINT_STEER 10                /* a ship */
#define HINT_ROW 11                  /* a boat */
#define HINT_SWIM 12
#define HINT_HOLD 13                 /* tight, when what one stands on shakes */

/* ---- hands.c: what the player has in their hands ---- */
void hands_tick(void);
void hands_draw(struct Frame* f);
extern int hands_reach;              /* 1: the player touches something now */
void hands_lamp(struct Frame* f);    /* nothing but the lantern */
void hands_flare(void);              /* its flame leaps up */
void hands_ring(void);               /* the player rings their own bell */

/* ---- life.c: small animals where it is light ---- */
void life_clear(void);
void life_tick(void);
void life_draw(struct Frame* f);

/* ---- save.c ---- */
/* The whole state; blocks only of the world that is loaded, those of the others lie in
 * files of their own. 0, or -1. */
int save_write(void);
int save_read(void);
int save_exists(void);
/* Begin anew: nothing is remembered. */
void save_new(void);
void save_edits_write(int world);
void save_edits_read(int world);
/* The bodies that save_edits_read has found, after body_from_marks. */
void save_bodies_back(void);
/* Free play has its own separate save files (/geode2/free.dat, free_world.dat). */
int save_free_exists(void);
int save_free_read(void);
void save_free_new(int seed);

/* ---- free play and procedural islands: land.c, free.c ---- */
#define FREE_SEA 24                  /* the highest block of the sea around an island */
void land_make(int seed);
/* The rows [z0, z1) of it: first step `seed`, which makes the heights, then, when all of
 * those are there, step `seed` + LAND_BLOCKS. */
#define LAND_BLOCKS 1000000          /* one more than the greatest seed */
void land_rows(int step, int z0, int z1);
int land_character(void);
/* On an island that nobody has been to: put up a ship that is not quite finished. */
void land_stocks(void);
int realm_enter_free(int seed);
int free_new(int seed);
int free_load(void);
void free_set_phase(int phase);
/* The hours are flying by to the next quarter of the day. */
int free_hurries(void);
int free_palette_open(void);
void free_palette_toggle(void);
void free_palette_pick(int block_type);
void free_palette_tick(struct Input* in);
void free_bell(int pitch, int x, int y, int z);
void free_root(int x, int y, int z);
void free_own_bell(void);
void free_tick(struct Input* in);
void free_draw(struct Frame* f);

#endif
