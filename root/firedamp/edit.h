#ifndef FIREDAMP_EDIT_H
#define FIREDAMP_EDIT_H

#include "cell.h"

/* Changes to the world that the game asks for. The process that simulates the
 * world carries them out before its next step, so nobody else ever writes a
 * cell while a stratum is played. */

#define EDIT_CELL 0                  /* put cell a at (x, y) if there is air or gas */
#define EDIT_FORCE 1                 /* put cell a at (x, y) whatever is there, except BEDROCK */
#define EDIT_POUR 2                  /* fill the air within r with material a; b of 256 cells */
#define EDIT_FIRE 3                  /* fire of hue a touches everything within r; b of 256 cells */
#define EDIT_BLAST 4                 /* break what is within r with force a (see edit_hard), hue b */
#define EDIT_CLEAR 5                 /* take away all loose and liquid cells and gases within r */
#define EDIT_TURN 6                  /* within r, turn material a into material b */
#define EDIT_SWEEP 7                 /* shove loose cells within r aside, along (a, b) */
#define EDIT_DIG 8                   /* throw out what is loose or soft within r */
#define EDIT_DOOR 9                  /* draw stamp number r of the look with its lower left corner at
                                        (x, y - 1), sunk into the ground by a rows; b & 1 mirrors it, and
                                        b >> 1 is how high it shall be, 0 for as high as it is painted */
#define EDIT_BOX 10                  /* fill r x a cells right of and below (x, y) with cell b, whatever is there */
#define EDIT_KINDLE 11               /* what burns within r burns at once, in hue a; b of 256 cells */
#define EDIT_SWAP 12                 /* in the r x a cells right of and below (x, y), turn material b & 63 into material b >> 6:
                                        a row of water taken away or added is how a level sinks or rises */

#define EDIT_LAY 13                  /* put material a within r, in the colours painted for it: something solid takes the place of
                                        all that is not, the rest only that of air and gas; AIR takes away everything
                                        but BEDROCK; b of 256 cells */
#define EDIT_CRUMBLE 14              /* glowing wood and coal within r fall to sparks */
#define EDIT_BUBBLE 15               /* hold water off within r: it is gone, and what stands around stays standing, until something
                                        else moves it. From r to a it comes back. Again and again with other numbers, that is
                                        a bubble which moves, shrinks and closes */
#define EDIT_STILL 16                /* air, gas and flames in r x a cells become the liquid b, and all of it falls asleep: water that
                                        stands where nothing holds it, as in the mouth of a pipe behind the fall that is drawn there */
#define EDIT_BUILD 17                /* as EDIT_BOX, but with material b in the colours painted for it: what has been broken is whole */

/* A door is as high as its opening: these rows of its picture are always at its top
 * and at its foot, and the ones between them repeat. */
#define DOOR_HEAD 14
#define DOOR_FOOT 14

/* A change of matter that the game asks for. */
struct Edit {
  short kind;
  short x;
  short y;
  short r;
  int a;
  int b;
};

/* How much force it takes to break a cell of a material; 255 never breaks. */
extern unsigned char edit_hard[MATS];

/* What a blast has torn loose: the newest is at (debris_count - 1) & (DEBRIS - 1). */
#define DEBRIS 256
struct Rubbish {
  short x;
  short y;
  short from_x;                      /* where the blast was */
  short from_y;
  int cell;
};

/* What blasts have torn loose, for the game to let fly. */
struct EditNews {
  int debris_count;
  struct Rubbish debris[DEBRIS];
};
extern struct EditNews* edit_news;

/* Reserve memory, make tables. Returns 0 or -1. */
int edit_init(void);

/* Carry out a list of edits. */
void edit_apply(struct Edit* list, int count);

#endif
