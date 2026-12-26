#ifndef CLEAVE_THINGS_H
#define CLEAVE_THINGS_H
#include "render.h"
#include "world.h"

/* What everything that moves looks like. */

/* Forget sparks and smoothed light, for a new game; or only what belongs to one
 * slot, for a new region. */
void things_reset(void);
void things_forget(int slot);

/* Advance sparks and other decoration by one tick, after world_tick. */
void things_tick(void);

/* Add everything visible to the display list, after scene_build. player is 0
 * for pictures seen by nobody in particular. */
void things_draw(struct Frame* f, int player);

/* A burst of n sparks from a point. dir is where they fly, or -1 for all
 * around; color is 0x0BGR. */
void sparks_burst(int* pos, int n, int dir, int color);

/* The player, as others see them, and their other self: figure.c. */
void figure_draw(struct Player* p);

/* The knitted end the visitor wears after the last room. */
extern int figure_scarf;

/* Models that are only for the eye: props.c. props_load reads them and returns 0
 * or -1. A prop is lit by light and stands where its entity says; mood is 0 to
 * 65536, how far it has come to what its signals ask of it. */
int props_load(void);
void prop_draw(struct Thing* t, int light[][3], int mood);

/* A model by its number (props.h), in the place of a machine. */
void prop_show(int model, struct Thing* t, int yaw, int light[][3], int mood);

/* The crystal of an idle thread, which is prop 0: crystal.c. */
void crystal_draw(struct Thing* t, int mood);

/* How loud each of the four idle threads is right now, 0..255: their lights
 * glow when they speak or sing. */
extern int things_voices[4];

/* Colours of the four, and of the call that one of them waits for. */
#define SOULS 5
extern int soul_color[SOULS];

#define COLOR_TEAL 0xBE2
#define COLOR_AMBER 0x29F
#define COLOR_PALE 0xEDD             /* passages of the building */
#define COLOR_ROSE 0xA7F             /* forks, and where two become one */

#endif
