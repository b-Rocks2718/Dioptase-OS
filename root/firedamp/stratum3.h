#ifndef FIREDAMP_STRATUM3_H
#define FIREDAMP_STRATUM3_H
#include "beast.h"

/* What the files of the Drowned Cistern share: stratum3.c with its water and its
 * gates, stratum3_works.c with what can be lit, turned and pulled,
 * stratum3_beasts.c with its creatures, stratum3_weir.c with the eel at the
 * end. */

/* ---- What outlasts the end of the program ---- */

/* saved.spare[3]: the lake's level in the lowest two bits, and above that a bit
 * for everything that works. */
#define LAKE_HIGH 0
#define LAKE_MIDDLE 1
#define LAKE_LOW 2
#define WORKS_SLUICE 0               /* nothing blocks the way of the water to the middle level */
#define WORKS_LOCK 1                 /* nor to the lowest */
#define WORKS_PIPE 2                 /* the lid of the pipe to the fountains is open */
#define WORKS_SONG 3                 /* the valves have been sung to */
#define SEEN_LOGS 4                  /* the valve that is stuck has shown what is in its way */
#define WORKS_BASIN 6                /* the basin in the baths is full, and its float holds a door open */
#define WORKS_LAST 7                 /* the last wheel has been turned, and the gates behind the third lamp are open */
#define SEEN_PRESSURE 8              /* the lake has pressed into the open pipe once */
#define SEEN_WEIR 9                  /* the Weir has shown itself */
#define SEEN_MIDDLE 10               /* it has been seen what opens with the lake at its middle level, */
#define SEEN_LOW 11                  /* at its lowest, */
#define SEEN_LAST 12                 /* and there when the last wheel has been turned */
#define WORKS_ALL 0x1FFF             /* all of that */
#define SIGNAL_WORKS 40              /* signals 40 .. 51 say the same to doors and vents */
#define SIGNAL_LEVEL 56              /* 56, 57, 58: the lake is at rest at that level */
#define SIGNAL_DUE 53                /* 53, 54, 55: what comes next needs it there, and it stands at another one */

int cistern_works(int bit);
void cistern_make(int bit);

/* All candles or globes of a group burn: the picture goes to the door or hatch that waits for their signal. */
void cistern_opened(int signal);

/* The level the lake is sent to; send it to another one. */
int cistern_wants(void);
void cistern_send(int level);

/* Is there pressure in the pipe to the fountains? */
int cistern_pressed(void);

/* The glass in the pump house shows the lake in small. The place (1/256 cells) of its mark for a level, and half as wide
 * as it is; returns 0 if there is no such glass. And a valve that is stuck makes the water in all glasses tremble. */
int glass_mark(int level, int* x, int* y);
void glass_tremble(void);

/* ---- Water that the game moves ---- */

/* Matter is simulated only around the picture, so water that has to rise and
 * sink as a whole is moved by hand: row by row it is put into the world or taken
 * out of it, everywhere at once. One body of water can fill several rectangles,
 * which all stand at the same level; dry ones are left out of them. */
#define WATERS 12
#define WATER_PARTS 14
struct Water {
  char* name;                        /* in the map */
  int parts;
  int x[WATER_PARTS];                /* cells; dry ones from left to right */
  int y[WATER_PARTS];
  int w[WATER_PARTS];
  int h[WATER_PARTS];
  int dry[WATER_PARTS];
  int rows[4];                       /* the levels it is made for */
  int level;                         /* its highest row that is full */
  int goal;
  int pace;                          /* 1/256 rows in a tick, when it has got going */
  int speed;                         /* and at the moment */
  int rest;                          /* 1/256 rows it has moved, but not shown yet */
  int sore;                          /* row up to which a hole in it is being filled, from below, */
  int sore_rows;                     /* and how many rows of that are left */
  int fight;                         /* the fight behind bars in whose room it is: number in the map, or -1.
                                        Then it stands at level 1, at 0 while the fight lasts and no sluice
                                        lever has been pulled, and at 2 when it is won */
};
extern struct Water* lake;           /* of the great hall; NULL if the map has none */

/* The one of that name, or NULL if the map has none. */
struct Water* water_named(char* name);

/* Send it to another level: a row of the world. */
void water_go(struct Water* w, int row, int pace);

/* What is broken of all that mends itself between two columns (cells) is whole again, as soon as Wick is out of its way. */
void cistern_mend(int left, int right);

/* Planks that mend themselves and lie below that row, which is that of the water, stop burning. */
void cistern_douse(int row);

/* A pump man has emptied his bucket over a place (cells). */
void cistern_poured(int x, int y);

/* ---- In stratum3_works.c ---- */

/* Find the candles and globes of the map that belong together, before it comes alive. */
void candles_find(void);

/* Do all of them burn that send that signal together? */
int candles_burn(int id);

/* Draw a plate at a place (1/256 cells) with a dot for each of these, as they hang, alight while that one burns. Nothing for
 * a signal that has no such group. */
void candles_plate(int id, int x, int y);

/* The nearest candle that burns within so many cells of a place; returns 0 if
 * there is none, else 1 and where it is, in cells. */
int candle_near(int x, int y, int range, int* cx, int* cy);

/* Water has been poured over them at a place (1/256 cells). */
void candles_wet(int x, int y);

/* A jelly's shock goes through the water at a place: globes within reach (1/256
 * cells) take it up. */
void globes_shocked(int x, int y, int reach);

/* Ticks for which a hall with sluice levers still runs empty: 0 the lock, 1 the
 * hall of the Weir. Shut its sluices at once. */
#define SLUICE_LOCK 0
#define SLUICE_WEIR 1
int sluice_open(int which);
int valves_sung(void);               /* how many tones of the valves' song have been heard, one after the other */
void sluice_shut(int which);
void sluice_waits(int which, int ticks);     /* it cannot be pulled before so many ticks from now */

/* Something breaks the levers of a hall: 1 for the one that was pulled last, or for one of them if none was, 2 for
 * all. They are whole again after a rest. */
void sluice_break(int which, int how);

/* Draw the lamps that lead from the middle of a hall (1/256 cells) to its levers. */
void sluice_rows(int which, int middle);

/* Register all that; let its time go on; forget what does not outlast a rest. */
void cistern_devices(void);
void cistern_devices_tick(void);
void cistern_devices_rest(void);

/* ---- In stratum3_beasts.c ---- */

/* Is it wet at a place (1/256 cells)? The highest row that is wet above a wet
 * place, at most so many cells up. */
int wet_at(int x, int y);
int water_top(int x, int y, int most);

/* Drops and foam that fly up from the surface, up to a speed. */
void splash_at(int x, int y, int many, int speed);

/* Water in an arc, as a part of what is being drawn: thrown from (x, y) with a
 * speed, r thick, the part of it that left there between `last` and `first` ticks
 * ago, as far as nothing is in its way. A thin one grows wider and breaks up as it
 * falls. */
#define GUSH_THIN 760
void gush(int x, int y, int vx, int vy, int r, int first, int last);

/* Colours of what is drawn from balls. */
#define C_WATER SKIN_BEASTS          /* what is thrown out of a bucket, or spat by a face */
#define C_FOAM (SKIN_BEASTS + 1)
#define C_SOFT (SKIN_BEASTS + 2)     /* 2: a crab without its pot */
#define C_GLASS (SKIN_BEASTS + 4)    /* 2: globes, and the light on them */
#define C_NOSE (SKIN_BEASTS + 6)     /* 2 */
#define C_BLOCK (SKIN_BEASTS + 8)    /* 2: broken masonry */

/* Register the creatures; find their moves and set their colours, which are
 * different in every stratum. */
void cistern_beasts(void);
void cistern_dress(void);

/* ---- In stratum3_weir.c ---- */

/* The same for the Weir; and what its hall does while it is not there. */
void cistern_weir(void);
void cistern_weir_dress(void);
void cistern_weir_tick(void);
void cistern_weir_draw(void);

/* How many cells high a wave runs through that hall, or 0; and, if they are wanted, where (cells) and which way: -1 or 1,
 * or 0 without one. */
int cistern_wave(int* x, int* way);

#endif
