#ifndef FIREDAMP_LAND_H
#define FIREDAMP_LAND_H
#include "look.h"

/* Builds the world of a stratum from its map.
 *
 * A map (data/N.map) is text that can be read and drawn with an editor. After a
 * few lines "name value" comes the word "grid" and as many lines of characters
 * as the stratum is high; one character stands for 16 x 16 cells. Then the word
 * "things" and a line for everything that is placed in it:
 *
 *   kind x y [word] [number [number]]
 *
 * with x and y in characters from the left and from the top, with a fraction if
 * need be (12.5). Among them there may be lines
 *
 *   say name text to the end of the line
 *
 * with what is told about a stamp of the look, a creature or a kind of thing to those who look at it (sight.h), or about
 * "goal-N", what has to be done at the goal with that number, from 0 on, to those who ask Marl (draught.h).
 * What the characters mean:
 *
 *   natural ground, with ragged edges:
 *     #  rock        H  hardrock (cannot be dug)     d  dirt
 *     c  ore (coal)  i  ice                          b  bone
 *     s  sand   %  rubble   n  snow   q  coal dust   z  salt
 *     p  black powder       y  sodium
 *   built, with straight edges:
 *     B  masonry     W  wood     M  metal            X  hardrock, dressed
 *     I  dressed ice             C  crystal          G  glass
 *     T  tallow      O  obsidian
 *     1 .. 8  the Damp's crust that yields to fire of hue 0 .. 7
 *     =  a floor of planks, 6 cells thick, at the upper edge
 *     -  the same in metal      r  the same with rails; green fire runs along both
 *     |  a wooden prop, 6 cells wide, in the middle
 *   thin things that hold on to whatever is solid beside them:
 *     ^  spikes      h  fungus   x  a web            v  vines, from above
 *   space:
 *     .  before natural wall     ,  before masonry   ;  before panelling
 *     (space) like . but the wall is open to the far view, with ragged edges
 *     ~ water   o oil   t tar   a acid   l lava   g glowing water   w wax
 *     f firedamp   k blackdamp   m miasma   u gloom
 *     All of these stand before the kind of wall their neighbours have.
 */

#define TILE 16
#define TILE_SHIFT 4
#define MAP_W 128
#define MAP_H 96

#define SAYS_MOST 8192               /* letters of what is told about things and goals, */
#define SAY_LINES 128                /* and lines of it */
#define THINGS 512                   /* those that do something come first: only the first 320 can be used up */
struct Thing {
  char kind[16];
  char word[16];                     /* first argument if it is not a number */
  int x;                             /* cells */
  int y;
  int value;                         /* first argument that is a number */
  int more;                          /* and the second */
};

/* The map of the present stratum, for all processes. */
struct Land {
  struct Look* look;
  unsigned seed;
  int built;                         /* goes up with every world */
  int edge;                          /* the colour of all metal of the map that one can stand on, in its upper row; 0: as painted.
                                      * For a stratum's dress() to set, where ledges would be lost before their background */
  char name[40];
  int width;                         /* characters */
  int height;
  int things;
  struct Thing thing[THINGS];
  int said;                          /* how many letters of says are in use: */
  char says[SAYS_MOST];              /* a name, 0, what is told about it, 0, and so on */
  int say_count;
  short say_at[SAY_LINES];           /* where in it each line begins */
  char grid[12288];                  /* MAP_W per row */
  unsigned short plan[12288];        /* by characters: the kind of wall behind it ('.', ',', ';' or ' ') << 8 | the material
                                      * if it is natural ground */
  char shines[MAP_H];                /* by rows: does something in the wall give light? */
  unsigned holes[768];               /* 8 words per row, a bit for every 8 cells: the wall has a hole there, or part of one */
};
extern struct Land* land;

/* Reserve memory. Returns 0 or -1. */
int land_init(void);

/* Read a map from memory. Returns 0, or the number of the line that is wrong. */
int land_read(char* text, int bytes);

/* Build the world from land->grid: first land_begin, with the stratum's look (in
 * memory all processes share, its palettes worked out) and a number that makes its
 * ragged edges; then land_rows for every row of characters, in any order and by
 * any process; when all are done land_rims in the same way, which gives the edges
 * of the ground and of the natural wall their colours; then whatever is stamped
 * into it; then land_finish for every row. */
void land_begin(struct Look* look, int seed);
void land_rows(int row);
void land_rims(int row);
void land_finish(int row);

/* Copy a prop into the world with its lower left corner at (x, y - 1). */
#define STAMP_MIRROR 1               /* turned round */
#define STAMP_FLAT 2                 /* all of it on the wall: nobody holds on to it or is stopped by it */
void land_stamp(struct Stamp* s, int x, int y, int how);

/* The cells of the look's stamp number n and its size; NULL if it has none. */
unsigned short* land_cells_of(int n, int* w, int* h);

/* The first row at or below (x, y) that is firm. */
int land_floor(int x, int y);

/* A cell of a material with the painted colour that belongs there. */
int land_cell(int mat, int x, int y);

/* Which of the seven shades of molten metal a place has. The veins they make hang
 * on places, so whoever moves lava has to ask again. */
int land_vein(int x, int y);

/* A material by its name in small letters ("water"), or -1. */
int land_material(char* name);

/* The kind of space or ground at a place on the map, '#' outside. */
int land_char(int col, int row);

/* The nth of the map's lines about something, from 0 on, and from the first again after the last of them; NULL if there
 * is none, which is known soon. */
char* land_says(char* about, int nth);

#endif
