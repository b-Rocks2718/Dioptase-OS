#ifndef DAY_H
#define DAY_H
#include "view.h"

/* The day (day.c): how light, sky, wind and sea are at each stage. A stage is a number of waters that stand in the
 * harbour; between two stages the day passes in some seconds. */

#define STAGES_OF_DAY 7
#define NIGHT_STAGE 7               /* mission hour beyond daylight progression */
extern int g_biome;                 /* parent selection, copied by day_light */
/* The light at a time of the day, 256 to the stage. */
void day_light(int time, struct Hour* h);
/* Apply a shower after day_light, intensity 0..16. */
void day_storm(struct Hour* h, int intensity);
/* Set the wind (wind.h) for it. */
void day_wind(int time);
/* The sea's level, a height. */
int day_sea(int time);

#endif
