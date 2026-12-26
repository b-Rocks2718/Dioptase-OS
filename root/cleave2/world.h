#ifndef CLEAVE_WORLD_H
#define CLEAVE_WORLD_H
#include "level.h"

/* The regions in motion: the player, of whom there may be two, boxes,
 * machinery and signals, advanced a sixtieth of a second at a time. Integer
 * arithmetic only and no input but struct Input, so a recorded list of inputs
 * always plays out the same way, on the guest and on the development machine. */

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
#define IN_SWAP 256                  /* look through the other one's eyes */

/* The controls of one tick. */
struct Input {
  int buttons;
  int turn;                          /* change of yaw and pitch, 1/65536 turns */
  int look;
};

/* Player's size, Q16 metres. These and all other lengths of a body hold for one
 * of size 0; see sized() in render.h. */
#define BODY_HALF 19660              /* 0.3 */
#define BODY_TALL 114688             /* 1.75 */
#define EYE_HIGH 104858              /* 1.6 */
#define CUBE_HALF 22938              /* boxes are 0.70 on a side: with a jump from the top of
                                        one nobody gets up 2 m */

/* Yaw, pitch and roll are those of somebody for whom `up` is up, see scene_eye. */
struct Player {
  int pos[3];                        /* middle of the feet */
  int vel[3];                        /* Q16 metres per tick */
  int up;                            /* direction 0..5 */
  int size;                          /* exponent of two */
  int yaw;
  int pitch;
  int roll;                          /* left over from a cleft, fades out */
  int level;                         /* ticks for which the gaze goes back to the horizon by itself */
  int sag[3];                        /* camera's offset from where it belongs, fades out */
  int grounded;
  int ground;                        /* what they stand on, see body.h */
  int air_ticks;
  int thrown;                        /* ticks for which a launch pad rules the flight */
  int adrift;                        /* floating without weight, curled up round their eyes */
  int holding;                       /* thing carried, or -1 */
  int through;                       /* 1 + the end they hold it through, or 0 */
  int hidden;                        /* ticks since it was last in sight */
  int dead;                          /* ticks since death, 0 while alive */
  int cause;                         /* DEATH_* */
  int burn;                          /* time spent in a beam */
  int stride;                        /* distance walked, for footsteps and legs */
  int recoil;                        /* ticks since the last shot, for the tool */
  int last_fired;
  int mouth[2];                      /* see body.h */
  int lost;                          /* ticks spent inside a wall, which must not be */
  int held;                          /* > 0 while still light holds them */
  int torn;                          /* > 0 while it passes by them, as they tore loose */
  int bench;                         /* 1 + the bench they sit on, or 0 */
  int sat;                           /* for so many ticks */
  int number;                        /* what is written on the wrist, or NO_NUMBER */
  int lent;                          /* 1 while that is the number of somebody else, given by a fork, */
  int before;                        /* and what was written there before */
  int walked;                        /* ticks since they last used their feet, */
  int looked;                        /* or turned their head: who rests is carried by a draught */
  int against;                       /* axes along which a wall is in the way of that, a bit each, */
  int around;                        /* and for how many more ticks they keep off it */
};

/* What was on somebody's wrist before a fork gave them a number, or what is now. */
int player_own_number(struct Player* p);

#define DEATH_VOID 1
#define DEATH_BEAM 2

/* Whoever walks through a fork is two from then on: the first remains the first.
 * All of them do what the input says. */
#define MAX_YOU 2
extern struct Player you[MAX_YOU];
extern int nyou;
extern int eyes;                     /* the one through whose eyes the picture is seen */

/* What the player has found: bits 0 and 1 are the ends that the tool can open,
 * the others are keepsakes. */
extern int tools;
extern int opened;                   /* ends opened by the player so far */
extern int warps;                    /* times they went through a passage */
extern int shot[3];                  /* where the last shot ended ... */
extern int shot_dir;                 /* ... and the way out of the wall there */
extern int shot_opened;              /* whether it opened anything */
extern int last_number;              /* given to somebody by a fork, until now */
#define NO_NUMBER 1000
#define FIRST_NUMBER 17              /* that of the player themselves */

/* Anything in a region that is not wall or player. */
struct Thing {
  int type;                          /* ENT_*, 0 when gone */
  struct LevelEntity* def;
  int pos[3];                        /* middle, or as each type says */
  int vel[3];
  int lo[3];                         /* extent */
  int hi[3];
  int up;                            /* boxes fall the other way */
  int top;                           /* box: which of its sides was up when hands or an end last
                                        turned it; a plumb changes only how it falls */
  int size;                          /* exponent of two */
  int solid;                         /* stops bodies */
  int on;                            /* driven, pressed, lit ... */
  int phase;                         /* 0..65536: how far a door, lift or button has moved */
  int timer;
  int yaw;                           /* boxes: which way the prism points, as for a player for
                                        whom `top` is up */
  int home;                          /* box: ticks until it is dropped again */
  int ground;                        /* box: what it rests on, see body.h */
  int mouth[2];                      /* box: see body.h */
  int lost;                          /* box: ticks spent inside a wall */
  int held;                          /* as in struct Player */
  int torn;
  int end;                           /* pairs, gates, forks: number of the end in cleft[], or -1 */
};

#define MAX_THINGS 200
#define MAX_SIGNALS 128

/* A straight piece of a beam, a still light or a bus, along an axis. */
struct Beam {
  int kind;                          /* ENT_EMITTER, ENT_STILL or ENT_BUS */
  int from[3];
  int to[3];
  int dir;
  int flat;                          /* bus: direction its walking side faces */
  int source;                        /* thing it comes from */
};
#define MAX_BEAMS 32

/* Everything in a region that can change. */
struct World {
  struct Thing thing[MAX_THINGS];
  int nthings;
  int signal[MAX_SIGNALS];
  int was_signal[MAX_SIGNALS];
  struct Beam beam[MAX_BEAMS];
  int nbeams;
  int time;                          /* ticks since the start */
  int done;                          /* ticks since its end was reached */
  int fired_events[4];               /* bit set of story events already raised */
  int hush;                          /* how much of their weight things have lost, 0..HUSH_FULL */
  int draught;                       /* 1 + the ENT_HUSH that carries people somewhere, or 0 */
};
#define HUSH_FULL 64
/* Whether the current world has so little of it left that people float. */
#define FLOATING (world->hush > 32)

/* For scene_sky: ticks that the stars have turned. They stand still in a hush. */
extern int sky_ticks;

/* One for each slot, and the one that is meant where nothing else is said.
 * Outside of world_tick that is the one the player is in. */
extern struct World worlds[SLOTS];
extern struct World* world;

/* What a region remembers when it is left and entered again, a bit for each of
 * its lasting changes (ENT_LOGIC, p4). The game keeps them. */
#define MAX_REGIONS 128
#define BOX_RETURN 45                /* ticks before a lost box, or a lost call, is back */
extern int world_memory[MAX_REGIONS];
#define MEMORY_SOLVED 1
#define MEMORY_READ 2                /* its line of the machine's log has been found, */
#define MEMORY_KEPT 4                /* and what somebody left there taken along */
#define MEMORY_RETURNED 8            /* of kernel_desk: whoever sat there has got up; forgotten when the
                                        game goes on after the end, so that it can be reached again */
#define MEMORY_ENDED 16              /* of kernel_desk: the same, and kept until a new game begins */

/* Sounds and story beats asked for during the last tick. */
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
#define CUE_DONE 21                  /* the region is solved */
#define CUE_TOOL 22                  /* something was picked up */
#define CUE_GONE 23                  /* a box dissolved */
#define CUE_DENIED 24                /* something is not for hands, or an end not for one's size */
#define CUE_GROW 25                  /* the player came out larger, */
#define CUE_SHRINK 26                /* or smaller */
#define CUE_TURN 27                  /* another way is down now */
#define CUE_HELD 28                  /* still light has caught something */
#define CUE_LET_GO 29
#define CUE_FORK 30                  /* there are two now */
#define CUE_JOIN 31                  /* and one again */
#define CUE_SWAP 32                  /* seen through the other one's eyes */
#define CUE_SIT 33
#define CUE_HUSH 34                  /* everything loses its weight, */
#define CUE_WEIGHT 35                /* or gets it back */
#define CUE_ARCH 53                  /* an arch is open now, because somebody waits: SOUND_ARCH of audio.h, */
#define CUE_TOO_SMALL 54             /* and what lies on a plate is not enough for it: SOUND_TOO_SMALL */
#define BENCH_EVENT 63               /* somebody has been sitting for another while */
#define CUE_EVENT 64                 /* CUE_EVENT + n: story event n of the region */

/* Something that has happened in this tick, for sounds and sparks. */
struct Cue {
  int what;
  int slot;
  int at[3];                         /* where it happened */
};
#define MAX_CUES 16
extern struct Cue cues[MAX_CUES];
extern int ncues;

/* Begin a new game, or a chamber by itself: the player is alone, normal and
 * has nothing. */
void world_new(void);

/* Nonzero while a region is played by itself, for a test or from a recording:
 * its gates say that they lead somewhere, although nobody can go there, so that
 * the doors before them open as they would. */
extern int world_alone;

/* Set up the region that has been loaded into a slot, from its beginning. Its
 * passages are open afterwards, but gates lead nowhere yet. */
void world_open(int slot);

/* Let the machines of a slot that nobody can see yet run for a while, so that
 * doors are open, boxes have fallen and signals are what they should be. Nothing
 * is heard of it. */
void world_settle(int slot, int ticks);

/* Put the player where the region in this slot begins; or at one of its gates,
 * as if they had come through it, if it has one of this number. */
void world_enter(int slot);
void world_enter_by(int slot, int gate);

/* Forget a slot, before level_drop. */
void world_close(int slot);

/* Advance one tick. */
void world_tick(struct Input* in);

/* Remember everything as it is now, and return to it: after a death the player
 * goes on from the last safe place. Time and the count of clefts keep running.
 * world_recall returns 0 if the region is not there any more. */
void world_store(void);
int world_recall(void);

/* Whether this is such a place: nothing burns, and the player stands on the
 * floor of the region with nothing sticking out over an edge, and will go on
 * standing there when a plumb that is drawn in comes back. */
int world_safe(void);

/* Camera position and angles for scene_eye; roll and sag included. */
void world_camera(int who, int* pos, int* up, int* yaw, int* pitch, int* roll);

/* What someone at from, looking along dir (Q30 unit vector), hits within
 * `reach` metres (Q16). Things have the numbers they have in the slot of `from`. */
struct Trace {
  int hit;                           /* 0 nothing, 1 wall, 2 thing */
  int pos[3];
  int dir;                           /* side of the wall or thing that was hit */
  int thing;
  int dist;                          /* Q16 */
};
/* What stops it besides walls and things: */
#define SEEK_HAND 0                  /* glass and bars */
#define SEEK_SHOT 1                  /* glass */
#define SEEK_LIGHT 2                 /* nothing */
void world_trace(int* from, int* dir, int reach, int skip, int seek, struct Trace* t);

/* The thing the player could use right now, or -1. */
int world_target(void);

/* Which ends a shot would open where the player looks: bits 0 and 1; and from bit
 * 2 on 1 + the class of the stone there, that of plain stone if it takes none. */
int world_can_open(void);

/* The unit vector a player looks along, Q30, and the point their eyes are at. */
void you_facing(struct Player* p, int* dir);
void you_eye(struct Player* p, int* at);

/* The space a player takes up. */
void you_extent(struct Player* p, int* lo, int* hi);

/* Which way is up at a point for somebody for whom it has been `up` until now. */
int world_plumb(int* at, int up);

#endif
