#ifndef FIREDAMP_ACT_H
#define FIREDAMP_ACT_H

/* Creatures that are put together from painted parts (skin.h) and move by moves.
 *
 * A pose says where each part of a creature is, as its painter has put them
 * together; a move is a row of poses with the time it takes from one to the
 * next. The game asks for a move and how long it has been going on, and draws
 * what is in between. Both are written in tools/parts/posesN.py and packed into
 * data/N.fig behind the parts:
 *
 *   static int walks;
 *   ... in dress():  walks = act_find("husk-walks");
 *   ... in draw():   skin_open();
 *                    act_draw(walks, b->age, b->x, b->y, 0, b->facing < 0, 256);
 *                    skin_close(b->flash);
 *
 * Between skin_open and skin_close there can be balls, limbs and single parts as
 * well, and more than one creature's moves. */

/* How it gets from one pose to the next. */
#define EASE_EVEN 0
#define EASE_SMOOTH 1                /* starts and ends slowly */
#define EASE_IN 2                    /* starts slowly: something falls, or strikes */
#define EASE_OUT 3                   /* ends slowly: something is thrown up */
#define EASE_SNAP 4                  /* quickly, a little too far, and back */
#define EASE_HOLD 5                  /* stays as it is until the time is up */

/* The number of a move, or -1. For finding it once, when the stratum is
 * entered: the numbers are different in every stratum. */
int act_find(char* name);

/* Draw a creature in a move that began `time` ticks ago, with its place at (x, y),
 * turned by an angle, mirrored to look left, and larger or smaller than it was
 * painted (256: as it is). A move that does not loop stays in its last pose. */
void act_draw(int move, int time, int x, int y, int angle, int mirror, int size);

/* For the next act_draw only: turn a part (skin_figure) by so much more around
 * its joint, clockwise when it looks right, or draw another one instead of it,
 * none for -1. At most 6 of these. */
void act_turn(int part, int more);
void act_swap(int part, int other);

/* For the next act_draw only: flatter or thinner all over, 256 as it is. */
void act_squash(int wide, int tall);

/* Ticks from the first pose to the last, and whether that time is over. */
int act_length(int move);
int act_over(int move, int time);

/* Where the joint of a part is in such a picture, and how far the part is turned
 * there. Returns 0 if the part is not in that move. */
int act_where(int move, int time, int x, int y, int angle, int mirror, int size, int part, int* px, int* py, int* pa);

/* For the next act_where only: a pose that has a part more than once, as two arms
 * have the same hand, is asked for its n-th appearance, counted from 0 in the
 * order in which they are drawn. */
void act_nth(int n);

#endif
