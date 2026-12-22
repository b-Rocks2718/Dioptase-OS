#ifndef CLEAVE_WORLD_H
#define CLEAVE_WORLD_H
#include "level.h"

/* The chamber in motion: the player, boxes, machinery and signals, advanced a
 * sixtieth of a second at a time. Integer arithmetic only and no input but
 * struct Input, so a recorded list of inputs always plays out the same way, on
 * the guest and on the development machine. */

#define TICKS 60                     /* per second */

/* Buttons held during a tick. */
#define IN_FORWARD 1
#define IN_BACK 2
#define IN_LEFT 4
#define IN_RIGHT 8
#define IN_JUMP 16
#define IN_USE 32
#define IN_FIRE0 64
#define IN_FIRE1 128

struct Input {
  int buttons;
  int turn;                          /* change of yaw and pitch, 1/65536 turns */
  int look;
};

/* Player's size, Q16 metres. */
#define BODY_HALF 19660              /* 0.3 */
#define BODY_TALL 114688             /* 1.75 */
#define EYE_HIGH 104858              /* 1.6 */
#define CUBE_HALF 24576              /* boxes are 0.75 on a side */

struct Player {
  int pos[3];                        /* middle of the feet */
  int vel[3];                        /* Q16 metres per tick */
  int yaw;
  int pitch;
  int roll;                          /* left over from a cleft, fades out */
  int sag[3];                        /* camera's offset from where it belongs, fades out */
  int grounded;
  int ground;                        /* what they stand on, see body.h */
  int air_ticks;
  int thrown;                        /* ticks for which a launch pad rules the flight */
  int holding;                       /* thing carried, or -1 */
  int hidden;                        /* ticks since it was last in sight */
  int dead;                          /* ticks since death, 0 while alive */
  int cause;                         /* DEATH_* */
  int burn;                          /* time spent in a beam */
  int stride;                        /* distance walked, for footsteps and legs */
  int tools;                         /* which clefts the tool can open: bits 0, 1 */
  int recoil;                        /* ticks since the last shot, for the tool */
  int last_fired;
  int mouth[2];                      /* see body.h */
  int lost;                          /* ticks spent inside a wall, which must not be */
};

#define DEATH_VOID 1
#define DEATH_BEAM 2

/* Anything in the chamber that is not wall or player. */
struct Thing {
  int type;                          /* ENT_*, 0 when gone */
  struct LevelEntity* def;
  int pos[3];                        /* middle, or as each type says */
  int vel[3];
  int lo[3];                         /* extent */
  int hi[3];
  int solid;                         /* stops bodies */
  int on;                            /* driven, pressed, lit ... */
  int phase;                         /* 0..65536: how far a door, lift or button has moved */
  int timer;
  int yaw;                           /* boxes: which way the prism points */
  int home;                          /* box: ticks until it is dropped again */
  int ground;                        /* box: what it rests on, see body.h */
  int mouth[2];                      /* box: see body.h */
  int lost;                          /* box: ticks spent inside a wall */
};

#define MAX_THINGS 64
#define MAX_SIGNALS 64

/* A straight piece of a beam or a bus, axis-aligned. */
struct Beam {
  int kind;                          /* ENT_EMITTER or ENT_BUS */
  int from[3];
  int to[3];
  int dir;
  int flat;                          /* bus: direction its walking side faces */
};
#define MAX_BEAMS 24

/* Sounds and story beats asked for during the last tick. */
#define MAX_CUES 12
#define CUE_NONE 0
#define CUE_JUMP 1
#define CUE_LAND 2
#define CUE_STEP 3
#define CUE_FIRE0 4
#define CUE_FIRE1 5
#define CUE_OPEN 6                   /* a cleft opened */
#define CUE_FIZZLE 7                 /* a shot that found no place */
#define CUE_WARP 8                   /* the player went through */
#define CUE_BUTTON_ON 9
#define CUE_BUTTON_OFF 10
#define CUE_DOOR 11
#define CUE_GRAB 12
#define CUE_DROP 13
#define CUE_THUD 14                  /* a box landed */
#define CUE_FLUSH 15
#define CUE_DIE 16
#define CUE_PAD 17
#define CUE_TICK 18                  /* a timer running down */
#define CUE_LIT 19                   /* a receiver caught its beam */
#define CUE_UNLIT 20
#define CUE_DONE 21                  /* the chamber is solved */
#define CUE_TOOL 22                  /* the tool was picked up */
#define CUE_GONE 23                  /* a box dissolved */
#define CUE_DENIED 24
#define CUE_EVENT 64                 /* CUE_EVENT + n: story event n of the chamber */

struct World {
  struct Player me;
  struct Thing thing[MAX_THINGS];
  int nthings;
  int signal[MAX_SIGNALS];
  int was_signal[MAX_SIGNALS];
  struct Beam beam[MAX_BEAMS];
  int nbeams;
  int time;                          /* ticks since the start */
  int opened;                        /* clefts opened by the player */
  int warps;                         /* times the player went through */
  int done;                          /* ticks since the exit was reached */
  int ncues;
  int cue[MAX_CUES];
  int shot[3];                       /* where the last shot ended ... */
  int shot_dir;                      /* ... and the way out of the wall there */
  int fired_events[4];               /* bit set of story events already raised */
  int last_buttons;
};

extern struct World w;

/* Start the loaded chamber from the beginning. */
void world_reset(void);

/* Advance one tick. */
void world_tick(struct Input* in);

/* Remember everything as it is now, and return to it: after a death the player
 * goes on from the last safe place. Time and the count of clefts keep running.
 * A chamber starts out with its beginning remembered. */
void world_store(void);
void world_recall(void);

/* Whether this is such a place: nothing burns, and the player stands on the
 * floor of the chamber with nothing sticking out over an edge. */
int world_safe(void);

/* Camera position and angles; roll and sag included. */
void world_camera(int* pos, int* yaw, int* pitch, int* roll);

/* What someone at from, looking along dir (Q30 unit vector), hits within
 * `reach` metres (Q16). */
struct Trace {
  int hit;                           /* 0 nothing, 1 wall, 2 thing */
  int pos[3];
  int dir;                           /* side of the wall or thing that was hit */
  int thing;
  int dist;                          /* Q16 */
};
void world_trace(int* from, int* dir, int reach, int skip, struct Trace* t);

/* The thing the player could use right now, or -1. */
int world_target(void);

/* Which ends a shot would open where the player looks: bits 0 and 1. */
int world_can_open(void);

/* The unit vector the player looks along, Q30. */
void world_facing(int* dir);

#endif
