#ifndef THING_H
#define THING_H
#include "land.h"
#include "land_format.h"

/* Whatever stands at a place of the land and means something: flags, springs, villages, giants. The list comes
 * with the land (LandThing, land_format.h); what each number of p[] says stands here with its kind. */

#define THING_FLAG 1                 /* a hill or tower with a flag. p0 its number, p1 the village it belongs to or -1 */
#define THING_SPRING 2               /* water comes out of the ground. p0 its number: 1..5 the five waters, 6..15 others; p1 how
                                        much: 1/32 m a step (20 a second) on each of nine cells, 6 is a brook, 14 a river; p2 from
                                        which stage of the day on (0: always) */
#define THING_VILLAGE 3              /* p0 its number 0..7, p1 how far it reaches, metres */
#define THING_GIANT 6                /* p0 which: GIANT_* */
#define THING_FIGURE 8               /* a figure that only stands there. p0 which (FIG_*), p1 its size in percent, p2 its movement,
                                        p3 from which stage on, p4 up to which (0: always) */
#define THING_COLUMN 12              /* warm air that rises. p0 how fast, dm/s, p1 how wide, metres, p2 how high, metres, p3 bits: in
                                        which stages of the day */
#define THING_LAMP 15                /* a light, lit from late in the afternoon. p0 colour 0x0BGR, p1 its size, cm */
#define THING_CAMP 18                /* p0 camp, p1 KIND_*, p2 variant, p3 route, p4 speed (negative loops), p5 fire.
                                        KIND_NONE records a waypoint of route p3, in file order. See ground.h. */
#define THING_KINDS 19

#define THING_ABSOLUTE 1             /* flags: z is a height, not over the ground */

#define GIANT_MOUTH 0
#define GIANT_TOWER 1
#define GIANT_BELL 2
#define GIANT_QUEEN 3
#define GIANT_KING 4
#define GIANTS 5

/* ---- While playing (thing.c) ---- */

#define NONE -1

struct Frame;
void things_open(void);
void things_beat(void);
void things_draw(struct Frame* f);
/* A thing by its kind and first number, NONE if there is none. */
int thing_find(int kind, int number);
/* Its height as it stands now, 16.16 m. */
int thing_z(int i);
/* Those within some 1600 m of us, renewed all the time: their numbers, and how many. */
#define NEAR_MOST 256
extern short g_near[NEAR_MOST];
extern int g_nears;
/* How far a thing is from us on the map, metres. */
int thing_far(int i);

#define REGION_DOWNS 0
#define REGION_HARBOUR 1
#define REGION_FLATS 2
#define REGION_ROCKS 3
#define REGION_LAST_SEA 4
#define REGION_FUNNELS 5
#define REGION_STRIPES 6
#define REGION_OLD_LAND 7
#define REGION_SEA 9                 /* 8 is free */
#define REGIONS 10

#endif
