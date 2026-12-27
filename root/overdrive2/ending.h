#ifndef ENDING_H
#define ENDING_H
#include "game.h"

/* The last minutes (ending.c), after one has taken the way to the right: the yard, standing still, the
 * morning, the names of those who made this. */

/* The car stands in the yard: from here on it runs by itself. */
void ending_begin(void);
/* 1 while it runs; it takes the beats of the game. */
int ending_runs(void);
/* A beat of it. Returns 1 when it is over: the first key of a new day has been pressed. */
int ending_beat(struct Input* in);
void ending_draw(struct Frame* f);
/* Whether somebody sits at the wheel by now. */
int ending_driven(void);
#endif
