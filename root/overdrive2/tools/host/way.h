#ifndef WAY_H
#define WAY_H
#include "../../car.h"

/* The way over all junctions from where a car is to a place of its region, for drivers of the test program
 * who are told where to go (way.c). */

/* Look for the shortest way that is open with the parts we have now. 0, or -1: none. */
int way_find(struct Car* c, int edge, int along);
/* Whether that way begins with turning round here. */
int way_turns(struct Car* c);
/* Where in the road one has to be here, for that way: *left and *right (16.16 m right of the middle, in the
 * edge's own direction), and how fast one may be to manage it. 0: anywhere. */
int way_lane(struct Car* c, int* left, int* right, int* speed);
/* The next edge on it, NONE: the goal lies on this one; *left: metres until there. */
int way_next(struct Car* c, int* left);
#endif
