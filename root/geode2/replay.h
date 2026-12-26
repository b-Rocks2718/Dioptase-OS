#ifndef REPLAY_H
#define REPLAY_H
#include "input.h"

/* Recordings of play: the state somebody begins with, what they do in every tick, and sums
 * of everything there is on the way. The host program writes them from tours
 * (tools/host/play.c, -record); the test on the machine plays them and must come to the
 * same sums. The game is integer arithmetic without any other input, so a difference
 * means that the two compilers, or the two machines, do not agree about something. */

#define REPLAY_MAGIC 0x32504552      /* "REP2" */
#define REPLAY_EVERY 256             /* ticks between two sums */
#define REPLAY_HEAD 4                /* words before the state: magic, ticks, words of runs, words of the state */
/* A run of equal ticks is three words: how many | controls << 16; turn << 16 | look
 * (16 bits); slot | scroll << 8. After the runs come the sums. */
#define REPLAY_WORDS 60000

/* A sum over the player, what is remembered, the things, bodies and changed blocks. */
unsigned replay_sum(void);
/* Play the recording in the file: 0, or one plus the number of ticks played at
 * the first mismatch. Return -1 if the recording cannot be read or
 * its world cannot be entered. */
int replay_play(char* path);

/* Begin once after entry and any initial placement, before the first tick.
 * This saves the current pose into st. Note each tick just before it is
 * played, and at the end get the words. */
void replay_begin(void);
void replay_note(struct Input* in);
int replay_end(unsigned** words);

#endif
