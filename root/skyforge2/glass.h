#ifndef GLASS_H
#define GLASS_H
#include "game.h"
#include "target.h"

/* The sun lance (glass.c): focuses direct sunlight from the nose lens into a
 * straight-ahead burning beam (ARM_LANCE in shot.h). Only fires when the sun is up and
 * the aircraft is out of shade (clouds, terrain shadows, night):
 *   - burns aircraft wings and targets straight ahead along the beam (HOW_RAY);
 *   - MELTS covers (ice) melt down into real flowing water (g_water, water_wake);
 *   - BURNS covers (weed, grass, paper, cloth) catch creeping fire and leave damp sand;
 *   - VITRIFIES covers (sand, damp) fuse into smooth, mirroring, uncuttable COVER_GLASS. */

void glass_open(void);
/* Advance creeping fires and, when `fire` is non-zero and direct sunlight reaches the
 * aircraft, fire the straight-ahead sun lance. Returns 1 if the beam fired (for heat). */
int glass_lance(int fire);
void glass_draw(struct Frame* f);

/* 1 when the lance trigger was held while blocked by shade, clouds, or night. */
int glass_shaded(void);
/* 1 if the focused beam is touching the ground right now; writes 16.16 m position to out[3]. */
int glass_spot(int* out);
/* 1 while the beam passes through this target or ends beside it. */
int glass_touches(struct Target* t);
/* 1 if the sun is up and world point (x, y, z) in 16.16 m stands in direct sunlight. */
int glass_in_sun(int x, int y, int z);

#endif
