#ifndef REPLAY_H
#define REPLAY_H
#include "input.h"

/* Record actual controls before game_beat consumes them. A replay owns the game
 * until it returns. It needs no drawing, audio process or writable save files. */
#define REPLAY_EVERY 600
#define REPLAY_NEW 0
#define REPLAY_REGION 1
#define REPLAY_RESUME 2

/* A fresh clock and player for each independent game in the same process. */
void game_replay_reset(void);
/* Choose the initial progress for a new game before recording it. */
void game_prepare_new(void);
/* Begin with the recorded progress, independent of the local save slots. */
int game_from_start(void);
/* Suppress automatic saves during playback only. */
extern int replay_playing;
/* Zero on agreement, -1 for a bad file or entry, beat + 1 on disagreement. */
int replay_play(char* path);
/* Capture st before entry, then the unmodified input to each beat. */
void replay_begin(int mode, int entry);
void replay_note(struct Input* in);
/* An immediate save followed by load in the script re-enters at the current bed. */
void replay_reload(void);
/* Write the final checkpoint as well. A full buffer fails the recording. */
int replay_end(char* path);
#endif
