#ifndef CLEAVE_SCENE_H
#define CLEAVE_SCENE_H
#include "render.h"

/* How the painted sky of each slot is turned: its x, y and z axes in the
 * region's, as the rows of m; pos is not used. scene_sky works it out for the
 * skies of all regions that are loaded, `time` ticks after they were at rest. */
extern struct Eye sky_turn[SLOTS];
void scene_sky(int time);

#endif
