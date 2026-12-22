#ifndef CLEAVE_RESTLESS_H
#define CLEAVE_RESTLESS_H

/* A player who never stops. It walks, looks, jumps, shoots, picks up and lets
 * go at random, now at what is in the chamber and now at nothing, and so gets
 * into situations that nobody who wants to solve the chamber would think of: a
 * cleft that closes on whoever stands in it, a box carried into its own hole.
 * The same seed always gives the same play, on the guest and on the
 * development machine. Used by the guest test and by tools/host/roam.c. */

/* Begin in the loaded chamber. From the first tick on the player can open the
 * clefts in `tools` (bits 0, 1), besides what the chamber gives them. */
void restless_start(int seed, int tools);

/* One tick, with dying, coming back and beginning anew as in the game. Returns
 * what is wrong with the world after it, or 0. */
char* restless_tick(void);

/* Everything that has happened since restless_start, as one number. */
extern unsigned restless_sum;

#endif
