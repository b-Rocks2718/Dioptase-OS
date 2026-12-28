#ifndef MISSION_H
#define MISSION_H
#include "target.h"
#include "shot.h"
#include "air.h"
#include "ground.h"
#include "blast.h"
#include "scene.h"
#include "hud.h"

/* The course of a mission (mission.c), and what a mission's own file (m_NAME.c) uses.
 *
 * A mission is a list of phases, each of which begins with `mission.since` 0. Its file has
 *   NAME_open   at the very beginning, and again whenever we stand up after a fall: the air and the ground are empty then,
 *               the land is as it was when we fell. Put those there who belong to more than one phase (look at `phase`).
 *   NAME_beat   with every beat, after everybody has moved: at AT(0) of a phase say where one stands up in it
 *               (mission_start), set its goals, call its enemies; then look at the events and count.
 *   NAME_draw   if it draws something of its own.
 * All three are entered in mission_table.c. */

#define CHAIN_BEATS 330              /* so long the last one brought down counts for the next */
struct Mission {
  int number;                        /* 1..24, 0: none runs */
  int phase;                         /* from 0; it is written by mission_next only */
  int storm;                         /* 0..16 rain, set by the mission opening */
  int since;                         /* beats of this phase */
  int beats;                         /* of the whole mission, without the scenes */
  int over;                          /* 0; 1 won, -1 lost: beats go on for the last picture */
  int points;
  int chain;                         /* how many were brought down one after the other: points times that, up to 8 */
  int chain_rest;                    /* beats until that is forgotten */
  int lives;
  int bonus;                         /* 1: the bonus goal has been reached, -1: it no longer can be */
  int middle[2];                     /* where it takes place, metres; */
  int far;                           /* whoever is farther off than that is called back */
  int start[4];                      /* where one stands up: x, y, over the ground, yaw: metres, degrees */
  int medal;                         /* when it is over: 1 won, 2 bronze, 3 silver, 4 gold */
  int raised;                        /* it is silver for a flight without a loss and with the bonus, not for the points */
  int fresh;                         /* and whether that is better than ever before */
  int unlocked;                      /* a plane (1..8) or a weapon (16 + ARM_*) that came with it, 0 */
  int time_points;                   /* what it consists of, for the last page */
  int hull_points;
  int bonus_points;
};
extern struct Mission mission;

/* ---- For the files of the missions ---- */

/* Where one stands up from now on: metres, over the ground, degrees. */
void mission_start(int x, int y, int above, int yaw);
/* The next phase: a checkpoint. The goals of the old one are cleared away. */
void mission_next(void);
void mission_won(void);
void mission_lost(char* why);        /* one short line */
/* What had to be prevented has happened. It costs a plane, and one begins again at the last checkpoint; with the last plane
 * the mission is lost. It takes effect when the mission's beat is over. */
void mission_failed(char* why);
/* The goals on the screen, slot 0..2: a line, and how many of how many (need 0: no count). A goal whose count is full gets a
 * tick by itself; the mission decides what follows. */
void goal_set(int slot, char* text, int need);
void goal_count(int slot, int n);
void dare_count(int n, int need);    /* the same for the goal of the star, where there is something to count */
int goal_full(int slot);
/* Whoever counts for a goal that is shown wears its colour, and nobody else: all of a kind that stand now get it, or lose it. */
void goal_mark(int kind, int on);
/* The mark says something about a place where there is nothing to do yet or any more: MARK_*. mission_mark makes it yellow again. */
void mission_mark_how(int slot, int how);
/* Whether no hill stands between our eye and a place (whole metres). */
int mission_sees(int x, int y, int z);
/* A deed of ours that we would not see: `mission_watch` for two seconds, but only if the place (whole metres) lies outside the
 * picture and not too far off, and at most once a minute. 1: we look. */
int mission_deed(int x, int y, int z);
/* A clock on the screen that runs down; at 0 `mission_time()` is 0. label: one word. 0 beats: no clock. */
void mission_clock(int beats, char* label);
int mission_time(void);
/* A place that is marked on the screen and the radar: metres; `text` one word or NULL. slot 0..3; off: x 0. */
void mission_mark(int slot, int x, int y, int z, char* text);
/* Somebody says something over the radio: who (HUD_HERON .. HUD_WARDEN), and the words, in capitals, at most 74 letters (two
 * rows; \n where the first ends). There is a voice for every text that stands in a say() of the sources: tools/lines.py
 * collects them. While somebody speaks others wait, at most two; `say_now` interrupts. */
void say(int who, char* text);
void say_now(int who, char* text);
int radio_busy(void);
/* What we have just done behind our back is seen: for so many beats (90 to 120) somebody else flies, nothing can hurt us, time
 * is slow at first, and the eye swings round our plane until that place (whole metres) lies beyond it. Nothing if somebody
 * else flies already. No cut: the land that is drawn is the land round us, so it should not lie much farther than 1 km. */
void mission_watch(int x, int y, int z, int beats);
/* The same for something large that is seen well from so many metres; a deed is from 420. */
void mission_watch_large(int x, int y, int z, int beats, int well);
/* A great flier has been brought down: the eye goes with him to the ground. To be called with every beat from then on, with the
 * slot that he had; 1 as soon as there is nothing more to see. */
int mission_downfall(int slot);
/* A bar for something large of theirs that is to fall, and one for something of ours that must not: 0..256; NULL: gone. */
void mission_bar(char* name, int part);
void mission_guard(char* name, int part);
void mission_bar_shield(void);       /* after mission_bar: nothing harms it at the moment, the bar is grey under a shield */
/* A beat number of this phase has been reached: for things that happen at a time. */
#define AT(seconds) (mission.since == (seconds) * 60)
#define EVERY(seconds) (mission.since % ((seconds) * 60) == 0)
/* Somebody of a kind has been brought down in this beat (events): how many. */
int fell(int kind);
/* Metres to 16.16 for places: shorter in the tables of missions. */
int mission_over(int x, int y, int above);   /* a height over the datum, metres: so far above the ground or water there */

/* A supply drone of ours hangs in the air there (whole metres, over the ground) until somebody has flown through its green
 * ring: that mends two fifths of the hull and loads everything. One at a time. */
void mission_supply(int x, int y, int above);
int mission_supplies(void);          /* its slot in the list of targets, NONE */

/* Something large over the picture for a second and a half: "WAVE 2". */
void mission_shout(char* text);
/* Points for something that is not a target: they are shown. */
void mission_points(int n, char* why);

/* ---- For everybody else ---- */
int mission_fell(void);              /* we have been shot down: stand up again, or it is lost. 0: no mission */
void mission_leads(struct Stick* s); /* the stick while me.leads */
void missions_introduce(void);       /* mission_table.c: which files belong to which number */
void mission_is(int number, void (*open)(void), void (*beat)(void), void (*draw)(struct Frame* f));
/* For a mission that has to put something back when it is over or given up. */
void mission_ends(int number, void (*shut)(void));
int mission_runs(void);              /* a mission is on, and we may be shot at */
void mission_begin(int number);      /* the land is put back, the first phase begins */
void mission_from(int number, int phase);      /* for tests: a later one */
void mission_beat(struct Input* in);
void mission_draw(struct Frame* f);
void mission_shut(void);
int mission_ended(void);             /* the last picture has been shown: time for the page with the points */
char* mission_why(void);             /* why it was lost */
int mission_prize(int number);       /* what it brings into the hangar: a plane (1..8), a weapon (16 + ARM_*), 0 */

/* What a mission is, for the pages of the war (mission_table.c). Its front says which zone of the world it is (g_biome: 1 the
 * emerald basin, 2 the citadel, 3 the shallows, 4 the caldera, 5 ice, 6 the taken land); a mission that plays elsewhere sets
 * g_biome in its open. */
struct MissionInfo {
  char* name;
  char* brief;                       /* one or two sentences */
  char* dare;                        /* its bonus goal in at most 24 letters */
  short front;
  short stage;                       /* the hour, 0..6, 7: night */
  short x;                           /* where it begins, metres, */
  short y;
  short z;                           /* over the ground */
  short yaw;                         /* degrees */
  short bronze;                      /* points in hundreds */
  short silver;
  short gold;
  short boss;
  short phases;                      /* how many it has */
  short special[2];                  /* ARM_* it recommends */
};
extern struct MissionInfo g_missions[MISSION_SLOTS];
/* Weapons without one of which a mission cannot be won, a bit for each ARM_*: a dam, a rim, a wall of ice. 0: any will do. */
int mission_takes(int m);

#endif
