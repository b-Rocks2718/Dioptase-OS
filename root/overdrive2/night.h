#ifndef NIGHT_H
#define NIGHT_H
#include "game.h"

/* The course of the night (night.c): it gets later with what has been done, not with the clock. */

#define HOUR_DUSK 0                  /* the last sun */
#define HOUR_AFTERGLOW 1
#define HOUR_BLUE 2
#define HOUR_NIGHT 3
#define HOUR_STARS 4                 /* the deepest, clear */
#define HOUR_RAIN 5
#define HOUR_LATE 6                  /* wet, nobody about */
#define HOUR_DEAD 7                  /* no colours */
#define HOUR_GREY 8                  /* one can see hands */
#define HOUR_DAWN 9
#define HOUR_DAY 10
#define HOUR_SNOW 11

/* How late it is here, by what has been done so far. */
int night_hour(void);
/* A region has been entered: it is that late at once. */
void night_open(void);
/* When it has got later meanwhile, the light goes over slowly. */
void night_beat(void);
/* The region paints the hour by itself: called in a beat, the next night_beat leaves g_hour alone. */
void night_keep(void);
/* For set pieces: go over to an hour within so many beats, whatever has been done (-1: back again); until the
 * next region at the latest. */
void night_force(int hour, int beats);
/* Two hours mixed: k 0..256 of b. */
void hour_between(struct Hour* to, struct Hour* a, struct Hour* b, int k);
/* The light of one of the hours above. */
void hour_of(struct Hour* to, int hour);
#endif
