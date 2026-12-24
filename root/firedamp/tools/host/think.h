#ifndef FIREDAMP_THINK_H
#define FIREDAMP_THINK_H

/* A fight by somebody who thinks ahead, for at most n ticks or until nobody is left;
 * prints how it went. tick is what a tick of the game is for the program. */
void think(int n, void (*tick)(void));

#endif
