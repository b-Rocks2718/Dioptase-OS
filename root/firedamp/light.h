#ifndef FIREDAMP_LIGHT_H
#define FIREDAMP_LIGHT_H
#include "loops.h"

/* Light, computed anew for every picture on a grid of blocks of 4 x 4 cells.
 *
 * Lamps (the salamander, sparks, explosions) shine in straight lines and throw
 * shadows. What glows in the world itself (fire, lava, fungus) and what the
 * lamps' light bounces off spreads by diffusion, a little further with every
 * picture. Both end up in light_tone, the logarithm of the light in the form
 * look.h describes, and light_slant, the direction most of it comes from. */

/* The grid is GRID_W blocks wide (loops.h): the picture and what can shine into
 * it. Its corner moves in steps of GRID_STEP blocks. */
#define GRID_H 88
#define GRID_ALL 9856
#define GRID_MARGIN 13               /* blocks at least left of and above the picture */
#define GRID_STEP 4
#define GRID_ASIDE 19                /* and at most to any side of it: GRID_W less the picture's 80 and GRID_MARGIN */

#define LAMPS 24
#define LAMP_REACH 48                /* blocks; the longest radius */
#define LAMP_MOST 2500               /* strongest colour of a lamp; 24 of them fit a halfword */
struct Lamp {
  int x;                             /* cells * 256 */
  int y;
  int reach;                         /* blocks at which it has faded out */
  int red;                           /* strength, 1024 = full */
  int green;
  int blue;
};

/* The light of one picture. There are LIGHTS of them, so that one can be worked out
 * while the pictures before it are still being painted. */
struct Light {
  int x;                             /* block at the grid's top left corner */
  int y;
  int col;                           /* first block the picture shows, counted from there */
  int row;
  unsigned open[64];                 /* light in the open by solidity, see light_develop */
  unsigned tone[GRID_ALL];           /* GRID_W x GRID_H */
  unsigned short bright[GRID_ALL];
  unsigned char slant[GRID_ALL];     /* direction, 0 .. SLANTS - 1; 12 is straight on */
};

/* The one in use by this process, chosen with light_use, and its parts. */
extern struct Light* light;
extern unsigned* light_tone;
extern unsigned char* light_slant;

/* Reserve memory, make tables. Returns 0 or -1. */
int light_init(void);

/* Choose which one to work on or to read from. */
#define LIGHTS 3
void light_use(int which);

/* Work out the light for a picture whose top left cell is (x, y), from the
 * blocks of the world, the lamps, and what light there is in the open without
 * any lamp (red, green, blue; 1024 = full). Pictures must be done in order. Then
 * every piece of the grid has to be finished with light_finish (pieces 0 ..
 * LIGHT_PIECES - 1, by any process, in any order), before the next picture is
 * begun. */
#define LIGHT_PIECES 6
void light_solve(int x, int y, struct Lamp* lamps, int count, int* ambient);
void light_finish(int piece);

/* Forget the light that has spread so far, after a jump to another place. */
void light_forget(void);

/* How bright it is at a cell, 0 to 128 in steps of 1/16 octave, 96 being full
 * light; 0 outside the picture. */
int light_at(int x, int y);

/* All the light of the picture mixed into one, in the same steps: red, green, blue. */
void light_mixed(int* mixed);

#endif
