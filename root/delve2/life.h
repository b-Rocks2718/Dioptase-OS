#ifndef LIFE_H
#define LIFE_H
#include "game.h"

/* The small life (life.c): subtle ambient wildlife, dust, drafts, drops, moths, light-fish,
 * glow-worms, butterflies, curtains, marbles, and distant eyes discovered procedurally from
 * what exists in each loaded region (lamps, water, faces, doors, clocks, ceilings).
 *
 * Strictly cosmetic: uses its own PRNG (never g_seed), saves nothing in st, holds its breath
 * while any great creature is awake, stays within 30 glows/strokes and 4 figures per frame,
 * and never imitates green crystal glitter or sign notes. */

/* Scan g_region once on region entry to discover local anchors (lamps, water, roses, etc.). */
void life_region(void);

/* Advance one 60 Hz world tick (lightweight, < 60,000 instructions). */
void life_tick(void);

/* Draw active small life into f, capped strictly at 30 glows/strokes and 4 figures. */
void life_draw(struct Frame* f);

/* Let nearby small life respond playfully to a sign (LIGHT, PUSH, SLEEP, HELLO). */
void life_sign(int sign, int x, int y, int z);

/* 1 while a House/Halls clock has been quieted by SLEEP (silences HUM_CLOCK). */
int life_clock_hushed(void);

#endif
