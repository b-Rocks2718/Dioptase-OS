#ifndef MAP_H
#define MAP_H
#include "game.h"

/* The folded road map from the glove box (map.c). It draws itself: what has been driven is a line, what
 * has only been seen a stub, and beside what bars a way stands what it is. */

/* Every beat: remember where we have been and what we have seen. */
void map_beat(void);
/* Open it; it lies over the picture until map_shut. */
void map_open(void);
void map_shut(void);
int map_is_open(void);
/* One beat with the map open: other sheets with left and right. */
void map_turn(struct Input* in);
void map_draw(struct Frame* f);
#endif
