#ifndef STRETCH_H
#define STRETCH_H
#include "game.h"

/* Twelve clocks, one running at most. The region owns both lines. */
#define STRETCHES 12
void stretch_open(void);
void stretch_beat(void);
void stretch_draw(struct Frame* f);
int stretch_won(int number);
#ifdef HOST_BUILD
/* Access for the measured runs in tools/host/bot_day.c. */
int stretch_active(void);
int stretch_elapsed(void);
int stretch_leg(void);
int stretch_replay(void);
#endif
#endif
