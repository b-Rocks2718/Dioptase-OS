#ifndef FIREDAMP_MOTE_H
#define FIREDAMP_MOTE_H

/* What can be picked up by running into it: bits of flame, and embers, the
 * money of the deep. They fly out, come to rest and are drawn to the hero. Flame
 * floats on water. */

#define MOTE_FLAME 0                 /* 4 points of flame */
#define MOTE_EMBER 1
#define MOTE_COAL 2                  /* five embers */

/* Take all of them away. */
void mote_clear(void);

/* Let some of a kind fly out of a place. If there are too many, old ones give way. */
void mote_add(int kind, int x, int y, int count);

/* Embers worth so much, in as few pieces as looks good. Returns what they are worth to whoever
 * wears the right tag. */
int mote_embers(int x, int y, int worth);

/* A great one is gone: a little later all that lies about comes to Wick from wherever it is, for as long as the end of
 * a great one may take. */
void mote_call(void);

/* They move, and are picked up; once a tick. Then they are put into the scene. */
void mote_tick(void);
void mote_draw(void);

#endif
