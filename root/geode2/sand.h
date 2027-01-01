#ifndef SAND_H
#define SAND_H
#include "game.h"
#include "sand_blocks.h"
#include "s_items.h"
#include "win.h"
#include "keep.h"
#include "terra.h"

/* The sandbox: survival and creative play in an endless world.
 *
 * It shares the engine with the story, and the player's way of moving, water, seeds,
 * current, fire and ships; what one has, how one digs and fights, who lives there and what
 * is shown are its own, in the files s_*.c. While it is played sb.on is 1, st.free is 1 and
 * st.world is WORLD_SAND, so that nothing of the story stirs. */

#define WORLD_SAND 13                /* the place in st.worlds that no world of the story has */

/* ---- what is remembered of a sandbox world, besides its blocks (keep.h) ---- */

#define SB_SURVIVAL 0
#define SB_CREATIVE 1
#define SB_CALM 0                    /* how hard it is */
#define SB_NORMAL 1
#define SB_HARD 2
#define DAY_TICKS 43200              /* twelve minutes; 0 is sunrise */
#define NIGHT_FROM 28800             /* the sun is down */

/* So many of an item; count 0: nothing. */
struct Stack {
  short item;
  short count;
};
/* A block in the world; realm -1: none. */
struct Where {
  int realm;
  int X;
  int y;
  int Z;
};
#define PACK 36                      /* the first nine are the belt */
#define WORN_COAT 0
#define WORN_CHARM 1                 /* and 2 */
#define WORN 3
#define HEART_GREEN 0                /* the eight hearts and their colours, in the order of the crystals */
#define HEART_BLUE 1
#define HEART_WHITE 2
#define HEART_YELLOW 3
#define HEART_VIOLET 4
#define HEART_RED 5
#define HEART_OPAL 6
#define HEART_BLACK 7
#define BOON_MOSS 0                  /* what food leaves behind for a while */
#define BOON_STRONG 1
#define BOON_QUICK 2
#define BOON_LIGHT 3
#define BOON_WARM 4
#define BOONS 8
#define SAND_LAMPS 32
#define STEEDS 2
struct Sand {
  int magic;
  int bytes;
  char name[16];
  unsigned seed;
  int mode;                          /* SB_SURVIVAL, SB_CREATIVE */
  int level;                         /* SB_CALM .. */
  int realm;
  int X;                             /* where the player stands: the block, and the rest in 16.16 */
  int Z;
  int part_x;
  int part_z;
  int y;                             /* 16.16 */
  int yaw;
  int pitch;
  int ticks;                         /* played */
  int time;                          /* of the day, 0 .. DAY_TICKS - 1 */
  int day;
  int health;                        /* points, two to a crystal */
  int most;                          /* points when nothing is wrong */
  int hearts;                        /* bit HEART_*: its power is one's own */
  int tools;                         /* grade of pick, axe and spade; 0: bare hands */
  int lantern;                       /* how good the lamp on the belt is, 0 .. 2 */
  int slot;                          /* of the belt */
  struct Stack pack[PACK];
  struct Stack worn[WORN];
  int boon[BOONS];                   /* ticks left */
  struct Where home;                 /* where one wakes */
  struct Where grave;                /* where one has died last, and what waits there */
  struct Stack lost[PACK];
  struct Where lamps[SAND_LAMPS];    /* lamp posts, for the opal way */
  unsigned had[16];                  /* bit n: item n has been in the pack */
  int beaten;                        /* bit HEART_*: its guardian; bit 8: the last one */
  int count[8];                      /* COUNT_*, for the book of days */
  int weather;                       /* 0 as it comes; 1 always clear, 2 always closed, 3 it always falls */
  int hints;                         /* bit: a key that needs no picture any more (s_hint.c) */
  unsigned lands;                    /* the book (s_lore.c): bit BIOME_*: one has been there */
  unsigned views;                    /* and there is a view of it */
  unsigned char beings[24];          /* what is known of each creature */
  int still;                         /* creative play (s_will.c): the hour does not go on; */
  int wing;                          /* how fast one flies, 0 .. 3; */
  int wild;                          /* creatures of the night come here, too */
  struct Where steeds[2];            /* tame striders; y 0: none */
  unsigned char beings_more[8];      /* what is known of the creatures from the 25th on */
  int lights;                        /* of the Eclipse, bit HEART_*: they burn; bit 8: it lies on its disc */
  struct Where gate;                 /* before the gate one has come out of last; y 0: none yet */
  int spare[4];
};
#define COUNT_DUG 0
#define COUNT_PUT 1
#define COUNT_MADE 2
#define COUNT_BEATEN 3
#define COUNT_DEATHS 4
#define COUNT_WAY 5                  /* blocks walked */
extern struct Sand sb;
extern int sand_on;                  /* 1 while the sandbox is played */

/* Is this power one's own? In creative play all are. */
int power(int heart);
/* May the player fly? */
int sand_flies(void);
/* A place of the window as a world place, and back: 0 if it is not in the window. */
void where_is(struct Where* w, int x, int y, int z);
int where_at(struct Where* w, int* x, int* y, int* z);

/* ---- s_game.c: the course of it ---- */

/* Begin a new world in a place for saved ones, or go on with one. 0, or -1. */
int sand_new(int slot, char* name, unsigned seed, int mode, int level);
/* 1: the file with all that has been built cannot be read; with `bare` one goes on without it. */
int sand_load(int slot, int bare);
/* Is there a saved world? 1, and what it says of itself goes to `out`; 0: the place is free; -1: there
 * is one that cannot be read. Only while no world is open. */
int sand_there(int slot, struct Sand* out);
#define SAND_SLOTS 6
void sand_save(void);
/* Save, and say whether one may leave: 0 if that did not work and the player does not know it
 * yet. There is a sign for it in the picture then, and the next time they may. */
int sand_may_leave(void);
/* Leave it: save, and everything is as the story needs it. */
void sand_leave(void);
void sand_tick(struct Input* in);
int sand_page(void);                 /* one of the pages is open, and the world waits */
void sand_draw(struct Frame* f);
/* Go to a place in this realm or in another: the picture fades, and there one is. y 0: on the
 * ground. */
void sand_travel(int realm, int X, int y, int Z);
/* It gets dark, and it is morning. */
void sand_dream(void);

/* ---- s_check.c: is this land the same on another machine? ---- */

/* Three sums over the window: blocks, light in the air, march words. */
void sand_sums(unsigned* out);
/* The same for SUM_WORDS / 3 places of a seed, brought up one after the other: how many words
 * there are. */
#define SUM_WORDS 15
int sand_check(unsigned seed, unsigned* out);

/* ---- s_item.c, s_pack.c, s_make.c: what one has ---- */

char* item_name(int item);
/* An item as a small picture, 16 x 16, with its number if that is not 1. */
void item_draw(struct Frame* f, int item, int count, int x, int y);
/* Put so many into the pack: how many found no room. */
int pack_add(int item, int count);
/* The same, and what finds no room lies at one's feet; and for something there is only one of, which
 * always finds room. */
void pack_give(int item, int count);
void pack_must(int item);
int pack_count(int item);
/* Take so many out: 1 if they were there. */
int pack_take(int item, int count);
struct Stack* pack_hand(void);       /* the chosen place of the belt */
/* A block of this kind, which one looks at, is what one wants in the hand. */
void pack_pick(int type);
/* The chest at a place of the window is no more: what was in it lies there. */
void chest_spill(int x, int y, int z);
int charm_worn(int charm);
/* The grade of the best weapon of a kind one has, 0: none. */
int pack_best(int kind);
/* The pack and what one can make, over the picture; `with` is the block one stands at (a
 * chest, a bench ...) or 0, at x, y, z of the window. */
void pack_show(int with, int x, int y, int z);
void pack_hide(void);
int pack_open(void);
/* What hangs on the pointer goes back into the pack, for the world is going to be saved. */
void pack_settle(void);
int pack_goods(int item);              /* for tests */
void pack_tick(struct Input* in);
void pack_draw(struct Frame* f);
/* So many of something that flies to the player, from a place (16.16). */
void loot(int x, int y, int z, int item, int count);
void loot_tick(void);
/* What is flying to the player comes into the pack at once, before they are somewhere else. */
void loot_gather(void);
/* What lies about in this realm belongs to what is saved of it (keep.h): it is written there, and is
 * back when the window is open. */
void loot_keep(void);
void loot_back(void);
void loot_clear(void);               /* nothing lies anywhere any more */
int loot_goods(int item, int listed);
void loot_draw(struct Frame* f);
void loot_shift(int dx, int dz);
/* Fill a chest at a place as such a place (PLACE_*) would have it. */
void loot_chest(int X, int y, int Z, int place);

/* ---- s_grave.c: where one has died ---- */

/* Whoever dies leaves what they carry where it happened, and it waits there until they come for it.
 * Weapons, worn things and tools stay with them. */
void grave_dig(void);
#define GRAVES 9
/* Is there grave n of GRAVES in this realm? Where it is goes to `at`. */
int grave_at(int n, struct Where* at);
void grave_tick(void);
void grave_draw(struct Frame* f);
int grave_goods(int item);

/* ---- s_hand.c: digging, putting, using ---- */

void hand_tick(struct Input* in);
/* Ticks to cut a block with what one has, 0: it does not go. */
int hand_time(int type);
/* The sound of a block, as SFX_DIG_SOFT and the like have them: 0 soft, 1 wood, 2 stone, 3 old
 * stone, 4 crystal, 5 metal, 6 sand, 7 snow; and whether one treads on it as on grass (1) or
 * leaves (2). */
int hand_voice(int type);
int hand_steps(int type);
/* How long the thing in the hand has been used, 0 .. 256, for the signs at the cross. */
int hand_progress(void);
void hand_draw(struct Frame* f);

/* ---- s_fix.c: fixtures, blocks that are models ---- */

void fix_tick(void);
void fix_draw(struct Frame* f);
/* E at a fixture: 1 if it answers. */
int fix_use(int x, int y, int z);
/* Does a block of this kind stand within five blocks of the player? */
int fix_near(int type);
/* Put one there, with the other half if it is a bed or a door: 0 if it cannot stand there. */
int fix_put(int x, int y, int z, int type, int face);
int fix_other(int x, int y, int z, int type, int* other);
/* The block of this kind that was there has just gone: what belongs to it and what stood on it
 * goes, too. */
void fix_gone(int x, int y, int z, int type);
/* One has lost its hold: away with it, and it lies there for the player, with what was in it. */
void fix_fall(int x, int y, int z);
/* A block has changed (edit.c). */
void fix_changed(int x, int y, int z, int before, int now);
/* A tile has come up at window (x0, z0), or is about to go. */
void fix_tile_in(int x0, int z0);
void fix_tile_out(int x0, int z0);
void fix_shift(int dx, int dz);

/* ---- s_body.c: health, food, falling, sleeping, dying ---- */

/* The player is hit for so many points, from a place, with a push (16.16 blocks a tick).
 * Coat, dodge and creative play are reckoned with here. 1 if it hurt. */
int sand_hurt(int points, int from_x, int from_z, int push);
void sand_heal(int points);
void health_tick(void);
/* The player has been put somewhere else: that was no fall, and there is air. */
void health_put(void);
/* Eat what is in the hand: 1 if it could be eaten. */
int sand_eat(int item);
void sand_sleep(int x, int y, int z);
/* How much breath is left under water, 0 .. 256. */
int sand_breath(void);

/* ---- s_power.c: what the hearts give, and s_gate.c: the ways between the worlds ---- */

void power_tick(struct Input* in);
void power_draw(struct Frame* f);
void power_shift(int dx, int dz);
void power_clear(void);
/* 1 while one sees what the violet bell has shown. */
int bell_shows(void);
/* E at a block of a gate: 1 if it was one. */
int gate_use(int x, int y, int z);
void gate_tick(void);
/* After one has come up somewhere: the gate one has come through has another side. */
void gate_arrive(void);
/* Whoever dies in a world and sleeps in another one comes to before the gate they came by: 1 and
 * the place, or 0 if they have come by none. */
int gate_wakes(struct Where* w);
void gate_clear(void);
void gate_try(int realm, int X, int Z);
int gate_white(void);

/* ---- s_fight.c: blows, arrows, the dodge ---- */

/* The left button: 1 if it is for the weapon and not for digging. */
int fight_tick(struct Input* in);
void fight_draw(struct Frame* f);
void fight_shift(int dx, int dz);
/* 1 while nothing can hit the player because they are dodging. */
int fight_dodges(void);
/* How far the head leans into a blow, in angles of 4096 to the turn. */
int fight_lean(void);
/* What the hands do with a weapon: which kind (KIND_*, 0 bare hands), and which picture: 0 at
 * rest, 1 and 2 drawn back, 3 and 4 the blow, 5 and 6 after it; the bow 1 to 3 drawn, 4 let go.
 * 0: nothing, they are free for something else. */
int fight_pose(int* shape, int* frame);
/* Grade of the blow or arrow, including an automatically chosen weapon. */
int fight_grade(void);
/* The right hand follows movement and actions once per tick, before the HUD. */
void hands_sand_tick(void);
void hands_sand_draw(struct Frame* f);
/* Is the player fighting just now, so that the hands do not dig? */
int fight_on(void);
/* Something makes noise at a place, 0 .. 255 loud. */
void mob_noise(int x, int y, int z, int loud);

/* ---- s_mob.c and s_mob_*.c: who lives there ---- */

void mob_clear(void);
void mob_tick(void);
void mob_draw(struct Frame* f);
void mob_shift(int dx, int dz);
void mob_tile_out(int x0, int z0);
/* Everything within a wedge before a place is hit: returns how many. yaw and half in angles,
 * reach 16.16. */
int mob_strike(int x, int y, int z, int yaw, int half, int reach, int harm, int push, int how);
#define HOW_SWORD 0
#define HOW_HAMMER 1
#define HOW_SPEAR 2
#define HOW_ARROW 3
#define HOW_BLAST 4
#define HOW_FIRE 5
#define HOW_FROST 6
#define HOW_SPARK 7
/* E before an animal: 1 if it answers. And while one rides it carries one where the keys say: 1. */
int beast_use(void);
int beast_ride(struct Input* in);
int beast_riding(void);
/* The nearest one that means harm within so many blocks, or -1; and where it is. */
int mob_near(int reach, int* x, int* y, int* z);
/* One of a kind (MOB_*) comes into the world there: its number, or -1. */
int mob_new(int kind, int x, int y, int z);

/* ---- s_guard.c: the guardians of the geodes ---- */

/* Somebody touches the heart of a geode, or strikes it: it wakes. */
void guard_touch(int x, int y, int z);
int guard_awake(void);
/* May somebody come to this place through a wall, or would that lead out of a fight? */
int guard_lets(int x, int z);
/* Does the air of the hall carry one, so that no fall hurts? */
int guard_carries(void);
/* 1 in a wind that opens the kite as soon as the key for it is held. */
int guard_winds(void);
/* 1 while a guardian moves the water of its hall itself; and is a place in there? */
extern int guard_tide;
int guard_waters(int x, int y, int z);
/* For tests: go to the nearest geode of a colour and wake what sleeps there; the player does not
 * fall, and it begins with that phase. geode2 sand SEED 0 0 100 + heart * 10 + phase. */
void guard_try(int heart, int phase);
void guard_tick(void);
/* Nobody is awake any more: one is about to be somewhere else. */
void guard_clear(void);
/* Is the block at a place one of the hall while there is a fight in it, so that no pick cuts it? */
int guard_holds(int x, int y, int z);
/* A block has changed that is not the guardian's doing (edit.c). */
void guard_changed(int x, int y, int z, int before, int now);
/* Whoever has died in a fight wakes in front of the shell, with everything they had: 1, and where. */
int guard_again(struct Where* w);
/* What one has won is one's own, even if one does not wait for the end of it. */
void guard_award(void);
/* The colour of the air in the hall, and how much of it there is, 0 .. 256. */
int guard_air(int* rgb);
/* Does the music belong to the fight? */
int guard_plays(void);
struct Mob;
/* A part of a guardian is hit (s_mob.c). */
int guard_struck(struct Mob* m, int harm, int yaw, int how);
void guard_draw(struct Frame* f);
/* The stone at the Edge: is that it, and a hand is laid on it. */
int guard_stone(int x, int y, int z);
void guard_lay_hand(void);
/* E in a fight: 1 if it was for that. And what is shown of it over the picture. */
int guard_use(void);
void guard_hud(struct Frame* f);
void guard_shift(int dx, int dz);

/* ---- s_sky.c: the hour, the sky, the weather ---- */

void sky_begin(void);
void sky_tick(void);
/* s_heart.c: the heart of a geode while its guardian sleeps. Is this block one, or the pillar under
 * one? y goes to the heart's. The colour of one that is close by and before the eye, or -1. The
 * pillar of light that stands where one has been takes somebody up: 1. */
void heart_clear(void);
void heart_tick(void);
void heart_draw(struct Frame* f);
int heart_holds(int x, int* y, int z);
int heart_near(void);
int heart_touched(void);             /* somebody reaches for it: 1 if it was close enough */
int heart_lifts(int x, int y, int z);
/* s_secret.c: what nobody tells anybody. A bell has been struck, a root has grown, the violet
 * bell has been rung. */
void secret_clear(void);
void secret_bell(int pitch, int x, int y, int z);
void secret_root(int x, int y, int z);
void secret_call(void);
void secret_tick(void);
void secret_draw(struct Frame* f);
/* s_sound.c: music, the room, what hums near by. */
void sound_begin(void);
void sound_tick(void);
void sky_draw(struct Frame* f);
/* How dark it is in the open, 0 day .. 256 deep night. */
int sky_night(void);
int sky_deep(void);                  /* how far under the ground the player is: 0 in the open .. 256 */
void sky_hour(int time);             /* it is this time now */
/* s_weather.c: what falls and floats. How closed the sky is, 0 .. 256; ticks of lightning
 * left; and what falls now (AIR_* there), or -1. */
void weather_tick(void);
void weather_draw(struct Frame* f);
int weather_cloud(void);
int weather_flash(void);
int weather_falls(void);

/* ---- s_hud.c, s_map.c, s_menu.c ---- */

void sand_hud_draw(struct Frame* f);
void sand_hud_tick(void);
/* A picture and a number at the side for a moment: that has come into the pack. */
void sand_hud_got(int item, int count);    /* below 0: so many are gone */
/* Every tick of a fight with a guardian: whose heart it is, and what is left of so many points
 * (HEART_* and life). The bar goes by itself. */
void sand_hud_guard(int heart, int life, int most);
/* A blow has come from there, 16.16 in the window: the picture says from which side. */
void sand_hud_struck(int from_x, int from_z);
int map_open(void);
void map_toggle(void);
/* The map at a lamp post, for whoever has the opal heart: a click on another one goes there. */
void map_way(void);
/* A saved world is begun (fresh) or gone on with; its map is written; once a tick, look at the
 * land around, piece by piece. */
void chart_begin(int slot, int fresh);
void chart_keep(void);
void chart_look(void);
/* A gate stands here, at a world place, whoever has built it. */
void chart_gate(int X, int Z);
void map_tick(struct Input* in);
void map_draw(struct Frame* f);
/* The place for saved worlds that this one lies in, or -1. */
int sand_slot(void);
/* How far one sees there, in blocks: a setting. */
void sand_sight(int blocks);

/* ---- s_wander.c: a test of the endless world ---- */

int wander(int shifts, unsigned seed, int every);
void stroll(int ticks, int* out);
extern void (*wander_picture)(void);
extern void (*wander_keep)(void);
extern void (*wander_compare)(void);

#endif
