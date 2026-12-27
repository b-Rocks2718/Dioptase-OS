#ifndef COURSE_H
#define COURSE_H
#include "game.h"

/* One beat of everything, and one picture: the game, or the page or the map that lies over it. The loop on
 * the machine (play.c) and the script player (tools/host/play.c) both call only these. */

/* 0 when the player leaves the program. */
int course_beat(struct Input* in);
void course_draw(struct Frame* f);
/* From nothing to the title: settings, the last night if there is one, its region. 0, or -1. */
int course_open(void);
/* Before the program ends: what must not be lost. */
void course_shut(void);
#endif
