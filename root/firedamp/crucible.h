#ifndef FIREDAMP_CRUCIBLE_H
#define FIREDAMP_CRUCIBLE_H

/* The crucible: an iron vessel as large as the picture, and a bench with a sample
 * of everything the world is made of. The mouse pours it in and clears it away;
 * what happens then is the simulation's business. Wick runs about in there with
 * every salt and special, and nothing can hurt it. There is no goal but a
 * notebook of what can be found out.
 *
 * It is played as stratum STRATUM_CRUCIBLE, which has no map, and borrows the
 * look and the creatures of one of the others. Nothing of it goes into the saved
 * game. */

extern int crucible_on;
extern int crucible_hall;            /* the stratum whose look it has, 1..7 */

/* On the way there, and on the way out again. */
void crucible_begin(void);
void crucible_end(void);

/* Choose another of the halls that Wick has seen for the background; and has one
 * been chosen since the crucible was set up? */
void crucible_other_hall(int step);
int crucible_moved(void);

/* Keep what is in the vessel, in a file, and put it back. There is room for one on each
 * of three shelves, of which one is chosen. Without being asked the crucible keeps what
 * was in it when Wick left; and it stays when another hall is chosen for the background. */
#define SHELVES 3
extern int crucible_shelf;           /* the chosen one, 0..2 */
int crucible_kept(void);             /* is there something on it? */
void crucible_keep(void);
void crucible_fetch(void);
void crucible_carry(void);           /* it is about to be set up anew: what is in it shall stay */

/* Cells in the vessel by material, so far in this round of counting. It is in state.c
 * for the reason that is given there. */
extern int crucible_counts[64];

/* ---- For game.c ---- */

/* Reserve memory. Returns 0 or -1. */
int crucible_init(void);

/* Fill in land, and give the look the colours that things have here; then, when the
 * hall is built, put the vessel into it; and when all else is ready begin. */
void crucible_map(void);
void crucible_dress(void);
void crucible_build(void);
void crucible_enter(void);

/* A place in it, cells, below which Wick can stand without being burned or drowned. */
void crucible_seat(int* x, int* y);

/* A key was pressed: returns 1 if it means something here. */
int crucible_key(int key);

/* Once a picture: what the mouse does. Then a tick. */
void crucible_hands(void);
void crucible_tick(void);

/* How many steps of the simulation to make instead of so many. */
int crucible_steps(int steps);

/* What stands in the vessel; and the bench, instead of the usual state of things. */
void crucible_draw(void);
void crucible_status(void);

/* ---- The notebook (screens.c) ---- */

#define NOTES 32
extern char* note_name[NOTES];
extern char* note_riddle[NOTES];     /* what to try, for who has not found it yet, */
extern char* note_told[NOTES];       /* and what it was, for who has */
int crucible_noted(int note);        /* has it been found out? */
int crucible_notes(void);            /* how many have */
extern int crucible_riddle;          /* the one that the notebook was open at last: it stays in the picture until it is solved. Or -1 */
void crucible_last_page(void);       /* the arrangement for whoever has solved all of them */

/* ---- What it can be filled with (crucible_sets.c) ---- */

/* The vessel's inside: from x IN_X up to IN_RIGHT, from y IN_Y up to IN_FLOOR,
 * counted from the picture's corner. */
#define VESSEL_X 48                  /* the picture's corner in the world, cells */
#define VESSEL_Y 48
#define IN_X 10
#define IN_RIGHT 310
#define IN_Y 8
#define IN_FLOOR 186

/* Fill the vessel, which is empty, with arrangement n: 0 is nothing, and the last
 * one is for whoever has filled the notebook. The world must be at rest
 * (crew_rest). Returns its name. */
#define SETS 12
char* set_build(int n);

/* For it: put a tap that keeps running. */
void crucible_tap(int x, int y, int mat, int hue);

/* Is a place, counted from the picture's corner, in the vessel and not in its
 * wall? */
int crucible_inside(int x, int y);

#endif
