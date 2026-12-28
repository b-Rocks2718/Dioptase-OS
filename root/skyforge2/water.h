#ifndef WATER_H
#define WATER_H
#include "land.h"

/* Water that runs and sand that slides (water.c). Both are worked out for the cells of the land that are not at
 * rest, WATER_RATE times a second. */

#define WATER_RATE 20

/* Whose water stands in a cell: a bit for each of the five waters that is in it, so that a spring's water is known for what
 * it is all the way down, whatever joins it; or one of the others. */
#define FROM_NOBODY 0
#define FROM_WATER(n) (1 << ((n) - 1))         /* n: 1..5 */
#define FROM_POND 64                 /* has always stood there, or comes from another spring */
#define FROM_SEA 255                 /* never runs dry and never rises over g_sea */
extern unsigned char* g_from;
/* Whether water n (1..5) stands in the cell with this index. */
#define HAS_WATER(at, n) (g_water[at] && g_from[at] < FROM_POND && g_from[at] & FROM_WATER(n))

/* How the water runs out of each cell: to the east in the high half, to the north in the low, signed, in 1/16 of a
 * height unit (1/32 m) of the whole cell a step. 0 where it stands. */
extern unsigned* g_flow;

int water_init(void);
/* After a land has been loaded: which water is whose, and nothing moves. */
void water_open(void);

/* A place where water comes out of the ground. One that lies in a lake only keeps the lake at its level: it gives when
 * somebody has opened a way out, and as long as there is one. */
struct Spring {
  short x;                           /* cell */
  short y;
  short rate;                        /* height units a step on each of nine cells */
  short from;                        /* its number */
  unsigned short level;              /* the height at which it stops; 0: never */
  short stage;                       /* from which stage of the day on */
};
#define SPRINGS_MAX 32
extern struct Spring g_spring[SPRINGS_MAX];
extern int g_springs;
extern int g_springs_stage;          /* the stage of the day that they go by */

/* Something has been done to the cells x0..x1, y0..y1: look whether water or sand there has to move. */
void water_wake(int x0, int y0, int x1, int y1);
void sand_wake(int x0, int y0, int x1, int y1);

/* A third of a step of water: call it with every beat. One step of sand. */
void water_beat(void);
void sand_step(void);

/* The sea moves towards this level by itself, one height unit a step. */
extern int g_sea_goal;
extern int g_lava;                    /* the active biome turns every wet cell into lava */

/* A body of water that is kept at a height by somebody (the harbour): its cells have FROM_HELD, take in everything and
 * never run dry. */
#define FROM_HELD 254
/* How much of whose water has run into it, height units of a cell; whoever reads it may set it back. */
extern int g_arrived[16];

/* What happens near a place, for the ears and the eyes: how much water moves within some 100 m (0..255), how fast the
 * fastest of it is (0..255), and where that is. */
struct Rush {
  int much;
  int fast;
  int x;                             /* 16.16 m */
  int y;
};
void water_near(int x, int y, struct Rush* r);

/* A byte for each cell in which this bit belongs to the forge: the cell is coming up. */
extern unsigned char* g_rising;
#define RISING 64
/* How much of a cell's ground lies loose, in height units: what has been thrown there by an explosion. Only that
 * slides when it is steeper than dry sand can stand; what has lain there for ever holds, or a cut at its foot would bring
 * down the hill. */
extern unsigned short* g_loose;

/* How many cells were looked at in the last step, for tests and tuning. */
extern int g_wet_cells;
extern int g_sliding_cells;

#endif
