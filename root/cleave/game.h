#ifndef CLEAVE_GAME_H
#define CLEAVE_GAME_H

/* The game from its title to its end. Returns when the player leaves it: 1
 * after the song at the end, otherwise 0. */
int game_run(void);

/* Play the recorded solution of a chamber without a player and leave; a
 * negative number plays all of them, and the song. */
void game_watch(int chamber);

/* Give the keyboard, the screen and the sound back, and end the other processes.
 * After game_run or game_watch, or out of the middle of them when Ctrl-C was
 * pressed. */
void game_close(void);

/* What there is to say once the terminal has its screen back: a line for a file
 * that could not be used, and one for each chamber that game_watch has played
 * to its end. Returns their number, and how many of them are failures. */
int game_report(int* failures);

extern char* chamber_names[13];

/* One picture of whatever is going on behind a menu, and the passing of time
 * with it. */
void game_backdrop(void);

#endif
