#ifndef CLEAVE_SEEK_H
#define CLEAVE_SEEK_H

/* seek: a program that plays a region by itself and looks for ways to its end.
 * Its parts:
 *
 *   seek_state.c   keeps situations of the whole simulation and returns to them
 *   seek_act.c     deeds: the small controllers that press the keys
 *   seek_map.c     where one can walk, fall and jump to from here
 *   seek_plan.c    what might be sensible to do now
 *   seek.c         the archive of situations, the search, dead ends
 *   seek_tell.c    a way that was found: made shorter, told, drawn, recorded
 */

/* One thing to do, described so completely that doing it again in the same
 * situation presses the same keys: a way to the end is a list of these. */
struct Deed {
  int what;                          /* DEED_* */
  int a;                             /* which end, thing, how long ... */
  int at[3];                         /* a place, Q16 metres */
};

#define DEED_NONE 0
#define DEED_WAIT 1                  /* a ticks */
#define DEED_UNTIL 2                 /* until a signal changes, at most a ticks */
#define DEED_LAND 3                  /* until standing on something, at most a ticks */
#define DEED_STEER 4                 /* the same, pushing towards a place */
#define DEED_WALK 5                  /* to a place, along the map */
#define DEED_PUSH 6                  /* straight towards a place, whatever is there, at most a ticks */
#define DEED_LEAP 7                  /* the same, jumping off after a ticks */
#define DEED_CUT 8                   /* end a at a place in sight */
#define DEED_TAKE 9                  /* box a */
#define DEED_PUT 10                  /* let go of the box, held towards a place for a ticks */
#define DEED_THROW 11                /* run towards a place and let go after a ticks */
#define DEED_PRESS 12                /* pedestal a */
#define DEED_ENTER 13                /* end a */
#define DEED_TEAR 14                 /* loose from still light */
#define DEED_SWAP 15                 /* eyes */
#define DEED_NOISE 16                /* any keys; a is the seed */
#define DEED_TAPE 17                 /* what a recording did, from tick a on */
#define DEED_LOOK 18                 /* at a place */
#define DEED_FLOAT 19                /* without weight: push off and paddle towards a place, at most a ticks */
#define DEEDS 20

/* What a deed counts for besides its time, in ticks: a way with few and plain
 * deeds is easier to understand and to do. */
int burden(struct Deed* d);

/* A deed of which only the first `ticks` were done. */
struct Step {
  struct Deed deed;
  int ticks;
};

/* ---- seek_state.c ---- */

/* The situation after stage_load becomes the one that all others are compared
 * with: only differences are kept. */
void state_begin(void);

/* Write what is needed to return to the present situation; returns the number
 * of words, at most STATE_WORDS. */
#define STATE_WORDS 12288
int state_save(int* to);
void state_load(int* from);

/* What has been used so far, see seek.c: it belongs to a situation, too. */
extern unsigned diary[4];

/* A number that depends on everything a situation consists of. */
unsigned state_sum(void);

/* ---- seek_act.c ---- */

/* What the last deed did, and who watches. watch is called after every tick. */
extern int act_ticks;                /* ticks since act() began */
extern int act_over;                 /* dead, done, or its time is up */
extern void (*act_watch)(void);
extern struct Input act_input;       /* of the last tick; its buttons are part of a situation */

/* Do a deed for at most `limit` ticks. */
void act(struct Deed* d, int limit);

/* One tick by hand. */
void act_tick(int buttons, int turn, int look);

/* Whether the end of the region is reached: its ENT_DONE, or goal_at if the
 * region has none or the caller wants another. */
extern int goal_at[3];
extern int goal_near;                /* Q16 metres; 0: ENT_DONE counts */
extern int goal_event;               /* or this event has to be raised, if it is not 0 */
int goal_reached(void);

/* A recording of inputs, as play.c writes them. Returns ticks or -1. */
int tape_load(const char* path);
extern unsigned tape_sum;            /* of all places on its way, 0 if it has none */

/* A small random generator, and a number of 0..n-1. */
extern unsigned rng;
int any(int n);

/* Q16 distance along the longest axis. */
int far_apart(int* a, int* b);

/* ---- seek_map.c ---- */

/* The map: places where the one who looks can stand, one for each cell. A place
 * is known by the number of its cell. */
#define HOW_WALK 0
#define HOW_DROP 1
#define HOW_JUMP 2                   /* up a step that is too high to walk */
#define HOW_LEAP 3                   /* over a gap */

/* An edge one can step off, and where that leads. */
struct Drop {
  int from;
  int to;                            /* the place, or cell, one falls onto */
  int high;                          /* cells */
  int deadly;                        /* a pit */
};
#define MAX_DROPS 256
extern struct Drop map_drops[MAX_DROPS];
extern int map_ndrops;

extern int* map_reached;             /* the places that can be reached, nearest first */
extern int map_count;

void map_begin(void);                /* after a region was loaded */
void map_look(void);                 /* from where the player is now */
int map_reaches(int place);          /* after map_look */
int map_way(int to, int* way, int* how, int max);   /* the places on the way there; how: HOW_* */
void map_middle(int place, int up, int size, int* at);   /* where the feet are who stands there */
int map_place(int* at, int up, int size);           /* the place of feet at a point, or -1 */
int map_free(int place);             /* for the player at hand, after map_look */
int map_stands(int place);           /* the same: 0 falls, 1 stands, 2 dies there */
int map_falls(int place, int up, int size);         /* where one lands who appears there, or -1; -2 a pit */
int map_step(int place, int dir);    /* the next cell in a direction, or -1 */

/* ---- seek_plan.c ---- */

#define MAX_PLAN 7
void plan_begin(void);               /* after a region was loaded */
/* What to do now; returns how many deeds were written to plan. */
int plan(struct Deed* plan);
/* How often a place has been seen by anybody; seek.c counts. */
int seen_at(int place, int up, int size, int here_too);

/* ---- seek_tell.c ---- */

/* Do the steps from the beginning. Returns whether the end was reached. */
int tell_replay(struct Step* steps, int n);
/* Leave out what a way does not need. Returns the number of steps left. */
int tell_shorten(struct Step* steps, int n, int seconds);
/* Finish steps that were broken off and add pauses where that makes it easier to
 * do again, if it costs little. Returns the number of steps, at most max. */
int tell_steady(struct Step* steps, int n, int max, int seconds);
/* How many of `tries` clumsy repetitions reach the end. */
int tell_clumsy(struct Step* steps, int n, int tries);
/* Tell a way in words, write name.dem and, with pictures, its moments. */
void tell(struct Step* steps, int n, const char* name, int pictures);
/* Only write its name.dem. */
void tell_quietly(struct Step* steps, int n, const char* name);
/* As tell, for a recording that has been loaded. */
void tell_tape(int ticks, const char* name, int pictures);
/* The situation at the beginning of the region, from which ways start for
 * tell_replay, tell_shorten and tell_clumsy. For the two that tell, the region
 * has to be loaded anew before, since only then it can be drawn. */
void tell_begin(int* first_state);
extern unsigned tell_keep[4];        /* events that must remain on a way that is made shorter, */
extern unsigned tell_need[4];        /* and what must be used */
extern unsigned tell_marks[4];       /* the events of the last replay */
extern unsigned tell_used[4];        /* its diary */
extern int tell_order[128];          /* the events in the order in which they were raised, */
extern int tell_events;              /* and how many: write_diary notes them */
extern int tell_ticks;               /* and its length */
extern int tell_cuts;

/* Note in the diary what the last tick made use of. */
void write_diary(void);

double now(void);

#endif
