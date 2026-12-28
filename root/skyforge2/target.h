#ifndef TARGET_H
#define TARGET_H
#include "game.h"

/* Everything that fights or can be shot at, ours and theirs, in one list (target.c), whoever moves and draws it: aircraft
 * (air.c), what stands and drives on the ground (ground.c), the open spots of giants (giant.c), we ourselves (slot 0).
 * Shots, locks, the radar, the marks on the screen and the minds of the flyers know nothing but this list. */

#define SIDE_US 0
#define SIDE_FOE 1
#define SIDE_WILD 2                  /* bites everybody */

/* What it is. Tens are groups. */
#define KIND_NONE 0
#define KIND_ME 1
#define KIND_WING 2                  /* one of our wingmen */
#define KIND_FRIEND 3                /* a boat, a truck, a tower of ours */
#define KIND_SPARROW 10              /* Thornling, a light swarm fighter */
#define KIND_DART 11                 /* fast, attacks along a line, rockets */
#define KIND_KETTLE 12               /* heavy bomber with a gunner in its tail */
#define KIND_WASP 13                 /* wild */
#define KIND_MINER 14                /* the courier: runs and drops mines */
#define KIND_ACE 15
#define KIND_AIRSHIP 16              /* and its parts: turrets, cells, bridge */
#define KIND_BALLOON 17              /* carries supplies */
#define KIND_MINE 18                 /* hangs in the air */
#define KIND_TANK 30
#define KIND_TRUCK 31
#define KIND_FLAK 32
#define KIND_DISH 33                 /* sees us above its height and calls others */
#define KIND_SITE 34                 /* missiles */
#define KIND_TRAIN 35                /* a wagon or its engine */
#define KIND_SHIP 36                 /* and its turrets */
#define KIND_DEPOT 37
#define KIND_BRIDGE 38
#define KIND_BUNKER 39
#define KIND_LIGHT 40                /* a searchlight */
#define KIND_GIANT 60                /* a giant's open spot */

#define TARGETS 128
#define TARGET_ME 0
/* A slot holds one physical hit volume until its owner releases it. */
struct Target {
  int x;                             /* its middle, 16.16 m */
  int y;
  int z;
  int vx;                            /* a beat: whoever aims at it leads by that */
  int vy;
  int vz;
  int reach;                         /* how far from its middle it can be hit, 16.16 m */
  short hull;                        /* what it still stands; a shot of a gun takes 1, a missile 12, a bomb 40 */
  short hull_most;                   /* 0: the slot is free */
  short worth;                       /* points for whoever brings it down */
  short owner;                       /* its number with whoever moves it */
  short lock;                        /* 0..256: how far our missiles have it */
  unsigned char kind;
  unsigned char side;
  unsigned short bits;
  unsigned char flash;               /* beats left of lighting up after a hit */
  unsigned char name;                /* NAME_* of an ace, 0: what its kind is called */
  unsigned char generation;          /* rejects stale missile locks */
};
extern struct Target g_target[TARGETS];
#define TARGET_LOCKS 1               /* missiles can follow it */
#define TARGET_GOAL 2                /* the mission wants it: marked wherever it is */
#define TARGET_GROUND 4
#define TARGET_HARD 8                /* guns only ping off it */
#define TARGET_HIDDEN 16             /* neither radar nor marks show it */
#define TARGET_PART 32               /* belongs to something larger: no mark of its own from afar */
#define TARGET_CLOSED 64             /* cannot be hurt just now (a giant that is not open) */
#define TARGET_FOCUS 128             /* prefer this mark over close guards near the crosshair */
#define TARGET_SHADE 256             /* not real: it flickers */

void targets_open(void);             /* the list is empty; slot 0 is us */
void targets_beat(void);             /* once a beat, first of all: flashes, and the list of events begins anew */
/* A new one; its place must be written in with every beat. NONE if the list is full. */
int target_new(int kind, int side, int owner, int hull, int reach, int worth);
void target_gone(int t);             /* without having been brought down */
/* Something hurts it: how much, who did it (a slot, NONE: the land, water), how (HOW_*). 1 if that was the end of it: its
 * hull is 0, an event says so, and its owner lets it fall and gives the slot back. */
int target_hurt(int t, int much, int by, int how);
#define HOW_GUN 0
#define HOW_MISSILE 1
#define HOW_BOMB 2
#define HOW_FLOOD 4
#define HOW_WALL 5                   /* it flew into the land, or the land fell on it */
#define HOW_RAM 6
#define HOW_RAY 7
/* The nearest of a side to a place within a cone about a direction (2.14), NONE. Range in 16.16 m. angle: its half, 65536 to the turn. */
int target_find(int side, int x, int y, int z, int* ahead, int angle, int far);
/* How many of a kind (KIND_NONE: any) and side stand; with these bits. */
int targets_left(int kind, int side, int bits);

/* What has happened in this beat, for the mission, the points, the voices. */
struct Event {
  short what;                        /* EVENT_* */
  short a;                           /* the slot */
  short by;                          /* who did it, a slot or NONE */
  short how;
  short kind;
  short name;
  int x;
  int y;
  int z;
};
#define EVENTS 64
extern struct Event g_event[EVENTS];
/* Who has taken the last of our hull, as he was in that beat, and how (HOW_*). Kind KIND_NONE: nobody that still flew. */
extern struct Target g_slayer;
extern int g_slain_how;
extern int g_events;
#define EVENT_DOWN 1                 /* a target has been brought down */
#define EVENT_HURT 2                 /* one of ours or of theirs with a name has been hit */
#define EVENT_BOMBED 3               /* a bomb of theirs has hit something of ours; a: the slot or NONE */
#define EVENT_LAUNCH 4               /* a missile is after us */
#define EVENT_NEAR 5                 /* it has missed us closely */
void event_new(int what, int a, int by, int how);

#endif
