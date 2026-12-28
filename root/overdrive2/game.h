#ifndef GAME_H
#define GAME_H
#include "frame.h"
#include "car.h"
#include "input.h"
#include "audio.h"

/* What the parts of the game know of each other. The game runs in beats of a sixtieth of a second
 * and knows nothing of the display; when there is time for a picture it fills in a frame. */

extern int g_ticks;                  /* beats of the game; they stand still in menus */
extern int g_beats;                  /* the same, but never still: for what blinks */
extern unsigned g_seed;              /* the game's own chance; what only glitters has another */

/* ---- What is kept (save.c) ---- */

#define REGION_COAST 0
#define REGION_CITY 1
#define REGION_HARBOUR 2
#define REGION_FLATS 3
#define REGION_PASS 4
#define REGION_TIDE 5
#define REGION_RING 6
#define REGION_HOME 7
#define REGIONS 8
/* The names of their files. */
extern char* g_region_file[REGIONS];

#define PART_SHUNT 1
#define PART_MAGNETS 2
#define PART_SKIRT 4
#define PART_WING 8
#define PART_OLD_LAMPS 16

#define THINGS_MAX 256               /* of a region */
#define EDGES_MAX 256
struct State {
  int region;
  int station;                       /* number of the last one, 0: the beginning of the region */
  int parts;                         /* PART_* */
  int lamps;                         /* how many there are: 4..8 */
  int valves;                        /* 0..6 */
  int cassettes;                     /* bits */
  int postcards;                     /* bits */
  int paints;                        /* bits */
  int paint;                         /* the one on the car */
  int radio;                         /* the cassette that plays */
  int rivals;                        /* bits: beaten */
  int films;                         /* bits: seen */
  int stage;                         /* how far the night has come: STAGE_* */
  int year;                          /* how often round */
  int stretch[12];                   /* best times of the day */
  int beats;                         /* played */
  int station_region;                /* where the last station is */
  int said[16];                      /* bits: which lines have been spoken this night */
  char keys[8];                      /* how often each key has been shown (hud.h), 3: known */
  int year_done;                     /* the last lamp of this night's last round is lit */
  int photos;                        /* bits: which have been taken (photo.c) */
  int met;                           /* bits: MET_* */
  int duels[8];                      /* RIVAL_*: beats of the shortest one by day, 0 none */
  int spare[5];
  unsigned char thing[2048];         /* REGIONS * THINGS_MAX: state of each thing that keeps one */
  unsigned char driven[2048];        /* REGIONS * EDGES_MAX: how much of each road has been seen */
};
extern struct State st;

/* What has happened in one region and is known in others (thing.c). */
#define MET_BUS 1                    /* the bus on the pass has been freed */
#define MET_LIGHTHOUSE 2             /* it burns again */
#define MET_KIT 4                    /* has been brought through the tunnel */
#define MET_HUT 8                    /* we have been at the window of the radio */
#define MET_MESH 16                  /* the first fence has given way */
#define MET_OLD 32                   /* we have been on a road that only the old lamps show */
void meet(int what);
int met(int what);

/* ---- Us ---- */

#define LAMPS_MOST 8
struct Me {
  struct Car car;
  int burning;                       /* bits: which lamps burn, from the left */
  int hurt;                          /* since the last blow, counting down from HURT_BEATS: not to be hurt again */
  int dark;                          /* beats since the last lamp went out, 0: they burn */
  int still;                         /* beats of standing still */
  int flash;                         /* beats left of a flash */
  int draught;                       /* beats left in somebody's slipstream */
  int gear;                          /* 1..5 */
  int shifted;                       /* beats since the last change */
  int shake;                         /* of the picture */
  int jump;                          /* -1, 1: wants to jump aside as soon as the car can, */
  int jump_left;                     /* for so many beats */
  int back;                          /* 0..256: looking back */
  int view;                          /* CAMERA_* */
  struct Spot safe;                  /* where one is set down after a fall */
  int thrown;                        /* beats left in which a wall counts as a blow: a rival has thrown us */
  int title;                         /* beats left of the name of the place */
  int found;                         /* beats left of showing what has been found, */
  int found_what;                    /* kind * 32 + number */
  int scene;                         /* 0 we drive; 1 no instruments; 2 nothing at all over the picture; 3 the
                                        eye goes round the car, too */
  int old;                           /* how bright the old lamps burn, 0..16 */
  int leave;                         /* beats since we have driven out of the region, 0 not */
  int arrive;                        /* beats left of coming in */
  int gloom;                         /* 0..16: how much of the lamps' light is missing where we are (their
                                        style is dark, but the road's own number for it does not know that) */
};
extern struct Me me;
extern int g_shakes;                 /* a setting: whether the picture shakes */
extern int g_keep;                   /* set by whoever changes something that must be saved soon */
#define CAMERA_BEHIND 0
#define CAMERA_LOW 1
#define CAMERA_BONNET 2
#define CAMERAS 3

/* Another car throws itself against us, or a wall: a lamp goes out. Returns 1 if it did. */
int me_hurt(void);
#define HURT_BEATS 70                /* for which nothing can hurt us again */
/* All lamps burn again. */
void me_mend(void);
/* How many burn. */
int me_lamps(void);
/* Somebody has been passed by a hand's breadth. */
void me_close(void);
/* One beat in the slipstream of a car. */
void me_draught(void);

/* ---- The course of things (game.c) ---- */

int game_new(void);
/* From the title into the night: a new one, or the one in st. 0, or -1. */
int game_begin(int anew);
void game_beat(struct Input* in);
/* A beat in which the game stands still behind a page: only what blinks goes on. */
void game_idle(void);
void game_draw(struct Frame* f);
/* Go to a region, to its start of this number (-1: the last station). 0, or -1: no such file. */
int game_enter(int region, int start);
/* The same, but the picture goes dark first and one keeps one's speed. */
void game_leave(int region, int start);
/* Open a region's file for all processes (play.c on the machine, tools/host/play.c here). */
int region_take(char* path);
/* For the Grand Prix (gp.c), which has beats and pictures of its own: the keys as hands on the wheel; the sounds, sparks
 * and smoke of what our car has just done; a beat of the eye, or `anew`: set down where it belongs; the eye and the
 * lights of a picture; our own car. */
void game_hands(struct Drive* d, struct Input* in);
void game_noises(struct Car* c, struct Drive* d);
void game_eye(int anew);
struct FigureDraw* game_draw_us(struct Frame* f);
/* The hour that holds here, mixed from two of hour.c. */
extern struct Hour g_hour;
/* How bright each style of lamp light is, 0..16, and a bit for each chunk that is not there now. */
extern unsigned char g_style[256];
extern unsigned char g_hidden[128];

/* ---- What glitters (spark.c) ---- */

#define SPARK_LIGHT 0                /* falls and goes out */
#define SPARK_SMOKE 1                /* rises, grows, covers */
#define SPARK_DUST 2
#define SPARK_FLOAT 3
#define SPARK_SPLINTER 4             /* wood, glass: falls, jumps once */
/* A new one: place and speed (a beat) in 16.16 m, how many beats, its size in units, 0x0BGR. */
void spark_new(int x, int y, int z, int vx, int vy, int vz, int life, int size, int colour, int kind);
void sparks_tick(void);
void sparks_draw(struct Frame* f);
void sparks_clear(void);
/* A lamp of a car bursts at a place (16.16 m) `far` metres from us, 0 if it is ours: embers as large on the glass
 * from afar as from near, which stay behind in our way. Whoever has got out of the way of somebody who throws
 * himself against a rail sees fifty metres ahead what came of it. */
void burst_new(int* at, struct Car* c, int far);
/* The star in that place, `age` beats later, for a quarter of a second. */
#define BURST_BEATS 16
void burst_draw(struct Frame* f, int* at, struct Lie* l, int age);
/* A colour times k sixteenths. */
int dimmed(int colour, int k);
void glow_add(struct Frame* f, int x, int y, int z, int size, int colour, int kind, int mirrors);
void stroke_add(struct Frame* f, int* a, int* b, int size, int colour);

/* The light of the hour on something that stands in the open, with that much of lamps (Sample.light). */
void light_of_hour(struct Tint* t, int lamps);
/* Whether a place may be seen from the frame's eye; `far` is how far it is, roughly. */
int in_sight(struct Frame* f, int x, int y, int far);
/* The first pose of a movement of a figure, and the one at `step` when it goes round and round. */
int figure_pose(int fig, int anim);
int figure_wave(int fig, int anim, int step);

/* Show what lies behind us in the mirror above the windscreen, for this picture. */
void mirror_show(struct Frame* f);
/* The colour in a tin of paint, 0x0BGR; -1 for the first: as the car always was. */
int paint_colour(int tin);

/* A figure at a car's place, with its lamps and their glows. `lamps`: bits as in the figure's list;
 * NULL if there is no more room or it cannot be seen. */
struct FigureDraw* car_draw(struct Frame* f, struct Car* c, int fig, unsigned lamps, int paint);
/* A figure that stands or moves at a place of a road and looks along at->yaw; NULL if there is no room. */
struct FigureDraw* road_draw(struct Frame* f, int fig, int pose, struct Spot* at, unsigned lamps);
/* The light of a car's headlamps on the road. `lamps` how many burn, `out` which are missing (bits). */
void beam_add(struct Frame* f, struct Car* c, int lamps, int out, int reach, unsigned colour);
#endif
