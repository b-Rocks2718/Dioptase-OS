#ifndef ENDING_H
#define ENDING_H
#include "game.h"

/* ending.c: the morning on the hill, the names, and what is left of the game afterwards. The
 * last evening itself is in r_small.c, the way up in r_shaft.c. */

/* Whether the hill that is loaded is the one in the morning. */
int ending_morning(void);
/* From now on it is; called on the way up. */
void ending_dawns(void);
/* What r_home.c hands over to it then. */
void ending_begin(void);
void ending_tick(void);
void ending_draw(struct Frame* f);
int ending_sign(int sign, int x, int y, int z);
/* It is dark after the last name. */
void ending_over(void);

#endif
