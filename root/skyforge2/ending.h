#ifndef ENDING_H
#define ENDING_H
#include "game.h"

/* The end of the war (ending.c): four planes over all six zones, from the evening into a new morning, and the names of
 * those who made this. The game itself flies: g_mode is MODE_END, and me.leads is LEADS_FILM so that nothing of the display
 * is drawn. */

void ending_open(void);
/* The keys for this beat, before game_beat. */
void ending_beat(struct Input* in);
/* 1 when it is over or somebody has held a key for a second. */
int ending_over(void);
/* The names, over everything else. */
void ending_draw(struct Frame* f);
#endif
