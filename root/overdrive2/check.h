#ifndef CHECK_H
#define CHECK_H

/* Deterministic headless simulation check shared by host and Dioptase guest.
 * Runs a fixed starting state for `region` through `beats` ticks of synthetic
 * driving without drawing or audio and returns a 32-bit checksum over all
 * gameplay state that subsequent beats depend on (0 if region entry fails). */
unsigned check_run(int region, int beats);

#endif
