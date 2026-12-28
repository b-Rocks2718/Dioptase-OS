#ifndef RACE_H
#define RACE_H
#include "game.h"

/* SKYFORGE 2 Races Mode (race.c, race_courses.c): four cups of four closed-loop
 * courses across the 8 x 8 km land, eight planes per race (us + seven named rivals),
 * three speed classes plus ghost time trials, wing drift with three spark levels,
 * slipstream, boost gates, six place-weighted pickups, and live land shaping that
 * persists across all laps and is restored after the race. */

#define RACE_CUPS 4
#define RACE_PER_CUP 4
#define RACE_COURSES 16              /* cup * 4 + course */
#define RACE_CLASSES 3               /* 0 light, 1 open, 2 ace */
#define RACE_PLANES 8                /* 0 = player, 1..7 = seven named rivals */
#define RACE_RIVALS 7
#define RACE_GATES_MAX 20
#define RACE_LAPS_DEFAULT 3

/* Speed classes passed to race_begin / race_trial. */
#define RACE_LIGHT 0
#define RACE_OPEN 1
#define RACE_ACE 2

/* Course flags (struct CourseInfo.flags). */
#define COURSE_WATER 1               /* underwater sections (enables swimming) */
#define COURSE_WAVES 2               /* travelling sea wave ride */
#define COURSE_NIGHT 4               /* night lighting with bright track lamps */
#define COURSE_SINGLE_LAP 8          /* grand tour: one long lap */

/* Gate flags in course waypoint tables. */
#define GATE_START 1                 /* gate 0: start / finish line */
#define GATE_BOOST 2                 /* rotating boost ring in this gate */
#define GATE_PICKUP 4                /* row of 4 pickup lights across this gate */
#define GATE_CHEVRON_L 8             /* sharp left bend: draw glowing bend chevrons */
#define GATE_CHEVRON_R 16            /* sharp right bend: draw glowing bend chevrons */
#define GATE_ABS 32                  /* z is absolute altitude over datum, not above surface */
#define GATE_UNDER 64                /* submerged underwater gate */

/* Six Sky League jet pickups (awarded by place when flying through a pickup row). */
#define PICK_NONE 0
#define PICK_GUST 1                  /* Afterburner: crisp forward plasma thruster surge */
#define PICK_MINE 2                  /* Plasma Mine: hovers behind tail and bursts with a crater */
#define PICK_SLING 3                 /* Seeker Pulse: homing disruption orb locking onto rival ahead */
#define PICK_SHIELD 4                /* Energy Shield: 6 s barrier absorbing mines, rockets, and lava */
#define PICK_ROCKETS 5               /* Rocket Pod: salvo of three fast unguided forward rockets */
#define PICK_GALE 6                  /* Slipdrive: big comeback warp surge for racers far back */
#define PICK_COUNT 7

/* Six planet-Dioptase zone biomes (matches theme.md and view.h). */
#ifndef BIOME_EMERALD
#define BIOME_EMERALD 0              /* Emerald Basin (Downs) */
#define BIOME_CITADEL 1              /* The Citadel (Harbour) */
#define BIOME_SHALLOWS 2             /* The Shallows (Flats, sea) */
#define BIOME_CALDERA 3              /* The Caldera (Rocks, Last Sea, Funnels; lava burns) */
#define BIOME_CRYO 4                 /* Cryo Spires (Stripes, sky) */
#define BIOME_TAKEN 5                /* The Taken Land (Old Land) */
#endif

/* Static metadata for menus and cup progression (race_courses.c). */
struct CourseInfo {
  char* name;
  char* cup_name;
  short cup;                         /* 0..3 */
  short index;                       /* 0..3 within cup */
  short stage;                       /* hour of day 0..6, 7 night */
  short laps;                        /* usually 3, 2 on Spire Spiral, 1 on Grand Dioptase */
  short flags;                       /* COURSE_* */
  short biome;                       /* BIOME_* (0..5) */
};
extern struct CourseInfo g_courses[RACE_COURSES];

/* One waypoint / gate of a closed course loop. */
struct CourseGate {
  short x;                           /* metres */
  short y;
  short z;                           /* metres above surface, or absolute if GATE_ABS */
  short hw;                          /* half-width in metres */
  short flags;                       /* GATE_* */
};

/* One of the seven named AI rivals with distinct colour and racing character. */
struct RivalInfo {
  char* name;
  short colour;                      /* 0x0BGR paint colour */
  short pace;                        /* base speed factor, 256 = class nominal */
  short lane;                        /* preferred lateral offset from centerline, metres */
  short skill;                       /* 0..256: apex & boost-ring craft */
  short mistakes;                    /* 1 in N chance per bend of a small wide drift */
  short style;                       /* 0 smooth, 1 aggressive diver, 2 drifter, 3 brawler */
};
extern struct RivalInfo g_rivals[RACE_RIVALS];

/* Final standings returned by race_over() for cup scoring and menus. */
struct RaceResult {
  int cup;
  int course;
  int speed_class;
  int trial;                         /* 1 if time trial */
  int place;                         /* player's finishing place 1..8 */
  int points;                        /* cup points earned by player (10,8,6,5,4,3,2,1) */
  int total_beats;                   /* player's total race time in beats */
  int best_lap;                      /* player's fastest lap in beats */
  int new_record;                    /* 1 if personal best / ghost beaten */
  int order[RACE_PLANES];            /* plane id (0=us, 1..7=rival) in finishing order 0..7 */
  int times[RACE_PLANES];            /* finish time in beats for each slot in `order` */
  int pts[RACE_PLANES];              /* cup points awarded to each slot in `order` */
};

/* Live HUD snapshot filled every beat for hud.c (or built-in fallback HUD). */
struct RaceHud {
  int active;
  int countdown;                     /* >0 during 3-2-1 countdown (beats left), 0 racing */
  int go_flash;                      /* beats left of "GO!" flash */
  int place;                         /* 1..8 */
  int lap;                           /* 1..laps */
  int laps;
  int beat;                          /* race clock in beats */
  int lap_beat;                      /* current lap time in beats */
  int best_lap;                      /* best lap so far, 0 if none */
  int speed_kmh;                     /* displayed speed in km/h */
  int drift_level;                   /* 0 none, 1 blue, 2 orange, 3 violet */
  int drift_charge;                  /* 0..256 */
  int slip;                          /* 0..256 slipstream charge */
  int pickup;                        /* PICK_* held */
  int shield;                        /* beats left of the Energy Shield */
  int wrong_way;                     /* 1 if heading away from next gate */
  int next[3];                       /* where the next gate stands, 16.16 m */
  int over;                          /* 1 if race finished */
  char* shout;                       /* active announcer banner, NULL if none */
  int shout_beats;                   /* beats left to display `shout` */
  int shout_colour;                  /* 0x0BGR colour of `shout` */
  int gap_ahead;                     /* beats to the plane ahead of us, 0 if none */
  int gap_behind;                    /* beats to the plane behind us, 0 if none */
  int ahead;                         /* who these two are, 1..7 */
  int behind;
  int split;                         /* last finished lap minus prior best lap, signed beats */
  int split_beats;                   /* beats left to display `split` (0: hidden) */
  int final_lap;                     /* beats left of final-lap notice (0: hidden) */
  int seeker;                        /* beats until a rival's seeker is here, 0: none */
  char* taunt;                       /* what a rival calls over the radio, NULL: nothing */
  int taunt_who;                     /* 1..7 */
};
extern struct RaceHud g_race_hud;

/* Accessors for course gate tables (race_courses.c). */
int race_course_gates(int course_id, struct CourseGate* out, int max_gates);
char* race_pickup_name(int pick);
int race_class_kmh(int speed_class); /* how fast a class flies under boost, in tens */

/* ---- Mode lifecycle (called from game.c / menus) ---- */
void race_open(void);
void race_begin(int cup, int course, int speed_class);
void race_trial(int cup, int course, int speed_class);
void race_beat(struct Input* in);
void race_draw(struct Frame* f);
int race_over(struct RaceResult* out);
void race_shut(void);

/* Status & bot helpers. */
int race_active(void);
int race_urgent(void);
int race_land_dirty(void);           /* 1 if player/pickups reshaped terrain during this race */
int race_biome(void);                /* active course biome BIOME_* (0..5), or 0 when inactive */
/* Fill out[0..4] with (x, y, z, hw_m, yaw) of the player's next gate (or gate `g`). */
int race_next_gate(int* out);
int race_gate_world(int g, int* out);
int race_nearest_boost(int* out);    /* 1 if a boost gate lies ahead within 450 m */
int race_nearest_pickup(int* out);   /* 1 if the next gate has a pickup row and we hold none */

#endif
