#ifndef HARBOUR_H
#define HARBOUR_H
#include "game.h"

/* The harbour without water (harbour.c): five waters can reach it. */
void harbour_open(void);
void harbour_beat(void);
/* The level of its water, a height; 0 while it is dry. */
int harbour_level(void);
/* Its middle, 16.16 m. */
#define HARBOUR_X M(4300)
#define HARBOUR_Y M(4000)
/* Water n (1..5) has come: also for tests. */
void harbour_arrive(int n);

#endif
