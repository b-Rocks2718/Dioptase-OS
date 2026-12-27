#ifndef PACE_H
#define PACE_H
#include "game.h"

/* Road reader (pace.c): looks ~2.5 seconds ahead along the road samples from
 * our car, detects upcoming bends (sharpness 1 hairpin to 6 slight kink, plus
 * tightens, opens, long, don't cut), crests, jumps, ice patches, bridges, and
 * tunnels, speaks them in Lou's voice (audio_pace), and draws the ICON_PACE_*
 * signs on the glass.
 *
 * Regions enable it whenever visibility drops (whiteout, dense fog, darkness)
 * or during stages where Lou navigates; pace_open() resets state on region
 * entry, pace_beat(active) runs once per 60 Hz beat, and pace_draw(f) draws
 * the active pace signs over the picture. */

/* Reset reader state when entering a region. */
void pace_open(void);

/* Advance the road reader one 60 Hz beat. When `active` is non-zero (e.g.
 * whiteout or blind chase), scans ~2.5 s ahead along the road and triggers
 * Lou's voice and glass signs in time for each bend or hazard. When `active`
 * is zero, lets any currently displayed sign fade out cleanly. */
void pace_beat(int active);

/* Draw the active pace sign and modifier icon on the glass. */
void pace_draw(struct Frame* f);

#endif
