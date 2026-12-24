#ifndef FIREDAMP_WORLDS_H
#define FIREDAMP_WORLDS_H

/* Reserve shared memory for the pictures. Returns 0 or -1. To be called after
 * game_init and, like all that is shared, before the crew starts. */
int worlds_init(void);

/* Build the strata from..to one after the other, look at some places of each, and
 * print a line of numbers that depend on every cell and every pixel. See worlds.c. */
void worlds_check(int from, int to);

#endif
