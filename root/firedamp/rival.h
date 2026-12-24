#ifndef FIREDAMP_RIVAL_H
#define FIREDAMP_RIVAL_H

/* The great ones, once more: a boss that was beaten in the story can be fought
 * again from the title, against the clock; and when all seven have been beaten,
 * all of them one after the other, with a single flame that is only fed a little
 * in between.
 *
 * Wick has what he would have had when he first stood before that hall, so that one
 * time can be compared with another. While such a fight is on, `saved` holds that,
 * the story's is put aside, and deep_boss is set: the lamps burn, and he stands
 * before the gate of the hall, as on the floors of the deep shaft that belong to
 * a boss. */

extern int rival_on;                 /* the stratum of the one that is fought, 0 for none */
extern int rival_row;                /* all of them in a row */
extern int rival_over;               /* how the last fight ended: 0 it has not yet, */
#define RIVAL_WON 1
#define RIVAL_LOST 2
extern int rival_first;              /* it was faster than ever before */

/* Room for the story's state; -1 if there is none. */
int rival_init(void);

/* Whether a stratum's boss has been beaten, and so can be fought here; 0 asks about
 * all seven. The best time, ticks, 0 if there is none. */
int rival_known(int stratum);
int rival_best(int stratum);

/* Prepare a fight; game_start goes there. And back to the story. */
void rival_begin(int stratum, int row);
void rival_end(void);

/* For game.c, in the story too, where the times of the first victories are taken:
 * a boss has appeared, or was beaten; a tick has gone by; Wick stands before the
 * gate. */
void rival_met(void);
void rival_beat(void);
void rival_tick(void);
void rival_enter(void);

/* The clock: this fight, or in a row all fights so far, ticks. */
int rival_time(void);

#endif
