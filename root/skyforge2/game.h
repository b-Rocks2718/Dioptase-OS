#ifndef GAME_H
#define GAME_H
#include "frame.h"
#include "input.h"
#include "fly.h"
#include "forge.h"
#include "water.h"
#include "wind.h"
#include "day.h"
#include "thing.h"
#include "audio.h"

/* What the parts of the game know of each other. The game runs in beats of a sixtieth of a second and knows nothing of
 * the display; when there is time for a picture it fills in a frame. */

extern int g_ticks;                  /* beats of the game; they stand still in menus */
extern int g_beats;                  /* the same, but never still: for what blinks */
extern unsigned g_seed;              /* the game's own chance; what only glitters has another */

/* ---- What is kept (save.c) ---- */

#define MISSIONS 24
#define MISSION_SLOTS 26             /* 1..24 war, 25 The Long Day, 0 none */
#define COURSES 16
/* What is kept from one flight to the next, and most of it in the save file. */
struct State {
  /* What has been won. */
  int medal[MISSION_SLOTS];          /* by mission: 0 not won yet, 1 won, 2 bronze, 3 silver, 4 gold */
  int best[MISSION_SLOTS];           /* points */
  int cup[12];                       /* by cup and three speeds: the best place, 0: none */
  int lap[COURSES];                  /* the best lap, beats */
  int time[COURSES];                 /* the best race */
  int day[5];                        /* the best endless battles, points */
  int planes;                        /* bits: which stand in the hangar */
  int plane;                         /* the one we fly */
  int paint;
  int arm[2];                        /* ARM_*: the two specials on board */
  int arms;                          /* bits: which there are */
  int seen;                          /* bits: pages and hints that have been shown once */
  char keys[16];                     /* by key (KEY_* of hud.h): how often it has been shown or used */
  /* The land as it is now: whoever begins a mission writes this in. */
  int waters;                        /* bits: which of the five stand in the harbour */
  int stage;                         /* the time of the day, 0..6, 7: night */
  int giants;                        /* bits: whose fight is over */
};
extern struct State st;

/* ---- Us ---- */

struct Me {
  struct Bird bird;
  int hurt;                          /* beats since the last blow, counting down: not to be hurt again */
  int falling;                       /* beats since we have been shot down; 0: flies */
  int hull;                          /* 0..100 as it was a beat ago; the truth stands in g_target[TARGET_ME] */
  int stung;                         /* 0..256: the red of a hit */
  int trail;                         /* the smoke of our fall */
  int armour;                        /* 256: a hit takes what it takes; more: less */
  int fig;                           /* the figure of the plane that we fly */
  int leads;                         /* somebody else holds the stick, and nothing can hurt us: LEADS_* */
  int swing;                         /* how far round us the eye still is, 65536 to the turn */
  int shake;                         /* of the picture, 0..256 */
  int view;                          /* CAMERA_* */
  int back;                          /* 0..256: looking back */
  int wall;                          /* beats until we run into something steep, 0: nothing there */
  int watch;                         /* 0..256: how far the eye has swung round to the place below (mission_watch), */
  int watch_beats;                   /* for how long still, */
  int watch_at[3];                   /* and where that is: 16.16 m */
  int watch_well;                    /* metres from which it is seen well: if it is farther away the eye takes a glass */
  int cam_yaw;                       /* where the eye looks, following us */
  int cam_climb;
  int cam_bank;
  int cam_far;                       /* how far behind it is, 16.16 m */
  int cut;                           /* reset the picture: the eye has jumped */
  int title;                         /* beats left of the name of the place */
  int place;                         /* and which */
  int wreck;                         /* our last plane lies on the ground and burns: the eye goes round the smoke */
};
extern struct Me me;
extern int g_invert;                 /* a setting: W is up */
extern int g_keep;                   /* set by whoever changes something that must be saved soon */
extern int g_shakes;                 /* a setting: whether the picture shakes */
extern int g_slow;                   /* refreshes of the display left in which time runs at a third: great blows */
#define LEADS_MISSION 1              /* its beginning and its end */
#define LEADS_BACK 2                 /* we were outside of the field and are turned round */
#define LEADS_FILM 3                 /* the film after the last mission (ending.c) */
#define LEADS_WATCH 4                /* we look at what we have done */
#define CAMERA_BEHIND 0
#define CAMERA_NEAR 1
#define CAMERA_WING 2
#define CAMERAS 3

#define HURT_BEATS 50
#define BLOW 34                      /* of a hundred: what a giant or a wall takes, */
#define BRUSH 20                     /* and somebody in the air whom we touch */
#define CEILING 3600                 /* metres over the datum */
#define PIPS 7                       /* lamps at each wing root */
/* A blow: a third of the hull goes, and we are thrown away from there. 1 if it did. */
int me_hurt(int x, int y, int z);
/* The same with somebody in the air, who is lighter. */
int me_brushed(int x, int y, int z);
/* Something throws us: 16.16 m a beat. */
void me_push(int vx, int vy, int vz);

/* ---- The course of things (game.c) ---- */

/* Read the land, set everything to the beginning. 0, or -1. */
int game_open(void);
/* Put our plane somewhere: metres over the surface, a yaw. */
void game_place(int x, int y, int above, int yaw);
void game_beat(struct Input* in);
void game_draw(struct Frame* f);
/* The eye behind us as it is now. */
void game_eye(struct Camera* c);
/* Everything that depends on the land, once it has been unpacked. */
void game_begin(void);
/* The time of the day, 256 to the stage; it follows st.stage slowly. */
extern int g_time;
/* The first pose of a movement of a figure, and the one at `step` when it goes round and round. */
int figure_first(int fig, int anim);
int figure_wave(int fig, int anim, int step);

#endif
