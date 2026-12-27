#ifndef EVENING_H
#define EVENING_H
#include "game.h"

/* The evening game (evening.c): unlocked after the end (SAVED_END) as a standalone
 * call-and-response rhythm game played in the small cave over the bed.
 *
 * The deep writes signs on the beat; you answer with the opposite (or the same when
 * written in gold) before its next sign begins. Strokes on the beat glow brighter and
 * count more. The lantern is your life (3 steps; 5 right in a row restore one). Every
 * ten answers a visitor sits along the wall in time with the music; when the lantern
 * goes out, everybody sleeps and the count appears in chalk five-bundles on the wall. */

/* 1 while the standalone evening game is running, 0 during normal play. */
int evening_active(void);

/* Enter the small cave and begin a fresh evening game; returns 0 or -1 on load error. */
int evening_begin(void);

/* Leave evening game mode cleanly without touching the player's main story save. */
void evening_stop(void);

/* Advance one 60 Hz beat inside game_beat(). */
void evening_beat(struct Input* in);

/* Draw prompts, beat glow, lantern, visitors, and chalk tallies inside game_draw(). */
void evening_draw(struct Frame* f);

/* Best right-answer count saved in /delve2/evening.dat. */
int evening_best(void);

/* Read-only snapshot for the host test bot (12 ints):
 *   0:phase  1:answered  2:score  3:lantern  4:streak  5:rule
 *   6:want_count  7:want0  8:want1  9:step_done  10:prompt_ready  11:time_left */
void evening_info(int* out);

#endif
